#### Note: please use [cmark-gfm](https://github.com/github/cmark-gfm) to transform this document into HTML.  Many markdown processors do not correctly handle embedded code blocks.

## Overview

`cdecl` is a C parser written in C.  The code interprets pre-processed declarations and outputs them as English sentences. Nearly all of the C11 standard is implemented excepting Unicode support, which would require replacement of all string-mangling functions with their wide-character alternatives.

Execution begins by stripping comments, quotation marks and a terminating semicolon.  Initializations are ignored since they are arguably part of program execution rather than parsing.  Once the input has been prepared, execution enters the stack-loading main loop and from there the tokenizer.  The tokenizer passes strings to code which classifies them and performs some degree of sanity-checking.  The output stage traverses the array-backed stack(s) created by the loader and prints corresponding English words.  It should be straightforward to modify the code to output an actual AST since the program implicitly assembles the data from which one is constituted.   Below is an image illustrating the data structures in an actual query.

[![Sample cdecl syntax tree showing linked lists of parsers, the parser stacks and arrays of identifier properties](https://github.com/chaiken/C-Exercises/blob/master/cdecl-syntax-tree.png)]

### Further limitations

`cdecl` processes input one line at a time and has no stored state.   While the program correctly processes typedefs, it therefore makes no use of the declared types in subsequent processing, nor does it consider the content of included headers when processing whole files.

## How to run the program

```console
$ make cdecl

$ ./cdecl "static inline unsigned long __cmpxchg(volatile void *ptr, unsigned long old, unsigned long new, int size);"
__cmpxchg is a(n) inline function which returns unsigned long and takes param(s) ptr is a(n) pointer to volatile void and old is a(n) unsigned long and new is a(n) unsigned long and size is a(n) int and which has static storage duration and internal linkage
```
Input may alternatively be piped to cdecl's stdin when a '-' is provided as an argument:

```console
$ echo "uint64_t hash(const char *seed, uint64_t key);" | ./cdecl -
hash is a(n) function which returns uint64_t and takes param(s) seed is a(n) pointer to const char and key is a(n) uint64_t
```

A third possibility is to process entire header files at once with the
`preprocess-and-strip-header.sh` shell script:

```console
$ ./preprocess-and-strip-header.sh /usr/include/stdlib.h

Input: extern int getloadavg (double __loadavg[], int __nelem);
getloadavg is a(n) function which returns int and takes param(s) __loadavg is a(n) array of double and __nelem is a(n) int and which has static storage duration and external linkage
```

Unfortunately the shell script is pretty stupid and does not handle multiline data structures, meaning that longer structs, unions, arrays and functions are not correctly passed to `cdecl`.

## Internals

The stack is populated in parallel with the creation of a parser context in `struct parser_props`.  The parser context holds the data structures and retains the state variables which are determined as parsing proceeds.

```c
struct parser_props {
  /* These latching bools keep track of which elements the parser has
   * encountered.  The output stage makes use of them.
   */
  bool have_type;
  bool have_qualifier;
  /* These bools describe the high-level identity of the parsed object. */
  bool is_function;
  bool is_enum;
  bool is_struct_or_union;
  bool is_pointer;
  bool is_function_ptr;
  bool is_typedef;
  bool is_declarator_list;
  bool is_inline;
  bool is_comment;
  bool is_variadic;
  /* Enumeration, function and struct objects contain subsidiary objects. */
  bool has_enum_constants;
  bool has_function_params;
  bool has_struct_or_union_members;
  char enumerator_list[MAXTOKENLEN];
  /* These parameters describe the internal parser state. */
  size_t num_identifiers;
  size_t cursor;
  size_t stacklen;
  char start_delim;
  char end_delim;
  char separator;
  /* These parameters describe the data members of the parser context. */
  struct token stack[MAXTOKENS];
  struct identifier_props ident;
  struct parser_props *prev;
  struct parser_props *next;
  struct parser_props *parent;
  /* The I/O streams are settable for the convenience of the tests. */
  FILE *out_stream;
  FILE *err_stream;
};
```

The `cdecl-debug` binary shows the accumulation of items in the stack as parsing proceeds:

```console
$ make cdecl-debug

$ ./cdecl-debug "uint32_t a, b[];"
Stack at 2573 is:
Token number 0 has kind type and string uint32_t
Stack at 2573 is:
Token number 0 has kind type and string uint32_t
Token number 1 has kind identifier and string a
Stack at 2949 is:
Token number 0 has kind type and string uint32_t
Token number 1 has kind identifier and string a
Token number 2 has kind identifier and string b
Stack at 2986 is:
Token number 0 has kind type and string uint32_t
Token number 1 has kind identifier and string a
Token number 2 has kind identifier and string b
b is a(n) array of and a is a(n) uint32_t
```

## Functions, structs, unions and enums

### Nested objects

In order to support nested objects like function parameters and struct/union members, the parser spawns subparsers whose order is maintained in a singly linked list.  Subparsers are necessary because the state variables which apply to the top-level struct, union or function may not apply to function parameters or struct/union members.  For example, one function parameter may be const char*, while another may be an enum.  The output section of the program walks the parser list and frees the elements as their output is printed.  The progressive linking of new parsers into the list is made visible via the cdecl-debug binary.

```console
$ make cdecl-debug
$ ./cdecl-debug "static inline unsigned long __cmpxchg(volatile void *ptr, unsigned long old, unsigned long new, int size);" | grep HEAD
HEAD at 1419: 0x7bb077cf00d0-->0x7e80787e0400
HEAD at 1419: 0x7bb077cf00d0-->0x7e80787e0400-->0x7e80787ea400
HEAD at 1419: 0x7bb077cf00d0-->0x7e80787e0400-->0x7e80787ea400-->0x7e80787f4400
HEAD at 1437: 0x7bb077cf00d0-->0x7e80787e0400-->0x7e80787ea400-->0x7e80787f4400-->0x7e80787fe400
```

Here there are 5 parsers, the top-level one for `__cmpxchg` and one subparser for each of the 4 function parameters.

Enumerations do not require subsidiary parsers to handle any enumeration constants, as the enumeration constants are simply strings which the parser can directly copy into the output, rather than subobjects which must themselves be parsed.

### Compound type names and instance names

`struct` is not a type name, nor are `union` and `enum`.   These keywords need accompanying identifiers to specify a type.   When one of them is encountered, the parser either copies an adjacent identifier into the type name or registers an error if a needed identifier is missing.   Any subsequent top-level identifiers are names of an instance of the struct, union or enum rather than part of the type name.

## Tight-binding of array, bitfield and pointer properties

Arrays and bitfields inside comma-separated declarator lists like

```console
uint32_t *cookie, init_val, b[2] = { 312, 111 };
```

also require special handling.  Spawning a list of parsers makes no sense for declarator lists, as the elements in the list are all at top level.  Thus all objects are const, or none are.  However, whether each element in a list describes a pointer, array or bitfield varies on a per-identifier basis.  The state variables which describe these properties must therefore bind to each of the identifiers individually, not to the overall parsing context.  The authors and maintainers of the C language made this tight-binding clear via the syntax, in that square brackets, asterisk and colon are by convention adjacent to the identifier name, or at least are separated from the next identifier by a comma. The result is

```console
$ ./cdecl "int a[3][], *b, c : 8;" 
c is a(n) bitfield of width 8 and b is a(n) pointer to  and a is a(n) array of 3x? int 

$ ./cdecl-debug "int a[3][], *b, c : 8;" | grep Identifier
Identifier 0:  has dimensions 2 and lengths 1
Identifier 1:  has no array dimensions or bitfield
Identifier 2:  bitfield of width 8
```

## Structs of arrays and arrays of structs

The identifier properties are stored in arrays which are members of `struct identifier_props`.  Each element in these arrays corresponds to an identifier on the stack.  The names of the identifiers are not stored in the struct, but the identifiers on the stack are kept in one-to-one correspondence with the struct-member array elements.

```c
struct identifier_props {
  size_t array_dimensions[MAXIDENTIFIERS];
  size_t array_lengths[MAXIDENTIFIERS];
  enum specifier_state last_dimension[MAXIDENTIFIERS];
  bool is_bitfield[MAXIDENTIFIERS];
  size_t bitfield_width[MAXIDENTIFIERS];
};
```

Note that whether an identifier is a pointer is not represented in the `identifier_props` struct.  Since pointerness is completely described by a bool and has no associated data, the easiest way to represent it was to put `*` on the stack.  Bitfields and arrays, on the other hand, have associated metadata.

One might naively expect instead an array of structs parser_props

```c
struct identifier_props iprops[MAXIDENTIFERS] {};
```

That kind of data structure exemplifies the [array-of-structs antipattern](https://en.wikipedia.org/wiki/AoS_and_SoA) which maximizes thrashing of cache lines.  While efficiency and SIMD friendliness are hardly critical for this toy program, the code is written in the more performant way.   Thanks to Glenn E. for explaining these concepts.

## Compatibility of object properties

Various combinations of object properties are not compatible with one another.   Thus `double` cannot be the type of a bitfield and only pointers can have the `restrict` property.    Evaluating the compatibility of qualifiers and types is complicated by the fact that qualifiers like `volatile` and `const` modify (for example) the return value of a function and occur before the type, but `const` and `restrict` appear after the type and the identifier.   The parser is therefore unable in some cases to assess compatibility until parsing is complete and the output stage runs.  `cdecl` has in general too much mixing of concerns between normalizing, stack-loading, tokenizing, classifying, error-checking and output code, but the need to move backwards and forwards over the input makes the complexity hard to avoid.

## Unit tests

`cdecl` has over 400 unit tests based on the [googletest](https://github.com/google/googletest) framework.

### How to run the tests

```console
$ make cdecl_test && ./cdecl_test
```

### Memory safety and sanitizers

As noted in the [README](https://github.com/chaiken/C-Exercises/blob/master/README) file, compilation proceeds via a hack copied from [Mike Long](https://github.com/meekrosoft).  Because of the baroque manner in which the tests are compiled, I've not been able to get `gcov` to work with them.  [Valgrind](https://valgrind.org) works fine with the binary:

```console
$ valgrind ./cdecl-valgrind "static inline unsigned long __cmpxchg(volatile void *ptr, unsigned long old, unsigned long new, int size);"
==447977== Memcheck, a memory error detector
==447977== Copyright (C) 2002-2026, and GNU GPL'd, by Julian Seward et al.
==447977== Using Valgrind-3.27.1 and LibVEX; rerun with -h for copyright info
==447977== Command: ./cdecl-valgrind static\ inline\ unsigned\ long\ __cmpxchg(volatile\ void\ *ptr,\ unsigned\ long\ old,\ unsigned\ long\ new,\ int\ size);
==447977== 
__cmpxchg is a(n) inline function which returns unsigned long and takes param(s) ptr is a(n) pointer to volatile void and old is a(n) unsigned long and new is a(n) unsigned long and size is a(n) int and which has static storage duration and internal linkage

==447977== 
==447977== HEAP SUMMARY:
==447977==     in use at exit: 0 bytes in 0 blocks
==447977==   total heap usage: 108 allocs, 108 frees, 141,669 bytes allocated
==447977== 
==447977== All heap blocks were freed -- no leaks are possible
==447977== 
==447977== For lists of detected and suppressed errors, rerun with: -s
==447977== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
```

The tests are compiled with [ASAN and UBSAN](https://github.com/google/sanitizers).  [clangtidy](https://clang.llvm.org/extra/clang-tidy/) reports that the code is clean except for many false-positive memory-leak reports.   While clang-tidy finds many actual bugs, it is (unlike valgrind) not aware of the [`__cleanup__` compiler attribute](https://accu.org/journals/overload/34/192/chaiken/), which both GCC and clang have supported since 2006.
