#include <fcntl.h>
#include <stdio.h>

#include "gmock/gmock.h"
#include "gtest/gtest.h"

#include <iostream>
#include <string>

#define DEBUG
#define TESTING

#include "cdecl.c"

using namespace ::testing;

void set_test_streams(struct parser_props *parser, FILE *fake_stdout,
                      FILE *fake_stderr) {
  parser->out_stream = fake_stdout;
  parser->err_stream = fake_stderr;
}

TEST(ProcessStringInputSuite, WellFormed) {
  char inputstr[MAXTOKENLEN];
  const std::string well_formed{"int x;"};
  EXPECT_THAT(find_input_string(well_formed.c_str(), inputstr, stdin),
              Eq(well_formed.size()));
  EXPECT_THAT(inputstr, StrEq("int x;"));
}

TEST(ProcessStringInputSuite, Empty) {
  char inputstr[MAXTOKENLEN];
  const std::string empty{""};
  EXPECT_THAT(find_input_string(empty.c_str(), inputstr, stdin),
              Eq(empty.size()));
  EXPECT_THAT(strlen(inputstr), Eq(0));
}

struct ProcessInputSuite : public Test {
  ProcessInputSuite() : fake_stdin(tmpfile()) {}
  ~ProcessInputSuite() override { fclose(fake_stdin); }
  void WriteStdin(const std::string &input) {
    ASSERT_THAT(fake_stdin, Ne(nullptr));
    // Without the newline, the code will seek past the end of the buffer.
    // On success, fread() and fwrite() return the  number  of  items  read  or
    // written.   This  number equals the number of bytes transferred only when
    // size is 1.
    size_t written = fwrite(input.c_str(), input.size(), 1, fake_stdin);
    ASSERT_THAT(written, Eq(1));
    // Otherwise stream may appear empty.
    ASSERT_THAT(fflush(fake_stdin), Eq(0));
    // Otherwise code will see EOF even though the buffer has content.
    rewind(fake_stdin);
  }
  FILE *fake_stdin;
  char inputstr[MAXTOKENLEN];
};

// Make certain that the
TEST_F(ProcessInputSuite, WellFormedStdin0) {
  // Without the newline, the code will seek past the end of the buffer.
  const std::string well_formed("int x;\n");
  WriteStdin(well_formed.c_str());
  /* strlcpy()'s return value includes the trailing '\0'. */
  EXPECT_THAT(process_stdin(inputstr, fake_stdin), Eq(well_formed.size()));
}

TEST_F(ProcessInputSuite, WellFormedStdin1) {
  const char stdin_indicator[2] = {'-', 0};
  char inputstr[MAXTOKENLEN] = {0};
  const std::string well_formed("int x;\n");
  WriteStdin(well_formed.c_str());
  EXPECT_THAT(find_input_string(stdin_indicator, inputstr, fake_stdin),
              Eq(well_formed.size()));
}

TEST_F(ProcessInputSuite, EmptyStdin0) {
  const std::string empty_input(";\n");
  WriteStdin(empty_input.c_str());
  /* strlcpy()'s return value includes the trailing '\0'. */
  EXPECT_THAT(process_stdin(&inputstr[0], fake_stdin), Eq(empty_input.size()));
}

TEST_F(ProcessInputSuite, EmptyStdin1) {
  const char stdin_indicator[2] = {'-', 0};
  const std::string empty_input(";\n");
  WriteStdin(empty_input.c_str());
  EXPECT_THAT(find_input_string(stdin_indicator, inputstr, fake_stdin),
              Eq(empty_input.size()));
}

TEST_F(ProcessInputSuite, TooLongStdin) {
  // clang-format off
  std::string too_long("01234567890ABCDEFGHIJKMLNOPQRSTUVWYZabcedfghijklmonopqrtsuvwyz0123456789tsuvwyz0123456789tsuvwyz0123456789tsuvwyz01234567890123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ;\n");
  // clang-format on
  WriteStdin(too_long.c_str());
  EXPECT_THAT(process_stdin(&inputstr[0], fake_stdin), Eq(0));
}

TEST(StringManipulateSuite, IsAllBlanks) {
  EXPECT_THAT(is_all_blanks(" "), IsTrue());
  EXPECT_THAT(is_all_blanks("a"), IsFalse());
  EXPECT_THAT(is_all_blanks(" a "), IsFalse());
  EXPECT_THAT(is_all_blanks(""), IsFalse());
  EXPECT_THAT(is_all_blanks("\0"), IsFalse());
}

TEST(StringManipulateSuite, TrimmedTrailingWhitepace) {
  char *trimmed = (char *)malloc(MAXTOKENLEN);
  EXPECT_THAT(trim_trailing_whitespace("a", trimmed), Eq(0));
  EXPECT_THAT(trim_trailing_whitespace(" b", trimmed), Eq(0));
  EXPECT_THAT(trim_trailing_whitespace("\0", trimmed), Eq(0));
  EXPECT_THAT(trim_trailing_whitespace("    ", trimmed), Eq(4));
  EXPECT_THAT(trim_trailing_whitespace("c    ", trimmed), Eq(4));
  EXPECT_THAT(std::string(trimmed), StrEq("c"));
  free(trimmed);
}

TEST(StringManipulateSuite, TrimmedLeadingWhitepace) {
  char *trimmed = (char *)malloc(MAXTOKENLEN);
  EXPECT_THAT(trim_leading_whitespace("a", trimmed), Eq(0));
  EXPECT_THAT(trim_leading_whitespace("c    ", trimmed), Eq(0));
  EXPECT_THAT(std::string(trimmed), StrEq(""));
  EXPECT_THAT(trim_leading_whitespace(" ", trimmed), Eq(1));
  EXPECT_THAT(trim_leading_whitespace("\0", trimmed), Eq(0));
  EXPECT_THAT(trim_leading_whitespace(" b", trimmed), Eq(1));
  EXPECT_THAT(std::string(trimmed), StrEq("b"));
  free(trimmed);
}

TEST(StringManipulateSuite, HasAlnumChars) {
  EXPECT_THAT(has_alnum_chars(""), IsFalse());
  EXPECT_THAT(has_alnum_chars("\0"), IsFalse());
  EXPECT_THAT(has_alnum_chars(";"), IsFalse());
  EXPECT_THAT(has_alnum_chars("\n"), IsFalse());
  EXPECT_THAT(has_alnum_chars("a"), IsTrue());
  EXPECT_THAT(has_alnum_chars("(a"), IsTrue());
}

TEST(StringManipulateSuite, GetKindBad) {
  EXPECT_THAT(get_kind(""), Eq(invalid));
  EXPECT_THAT(get_kind(";"), Eq(invalid));
  EXPECT_THAT(get_kind("@"), Eq(invalid));
  EXPECT_THAT(get_kind("\0"), Eq(invalid));
}

TEST(StringManipulateSuite, GetKindQualifiers) {
  EXPECT_THAT(get_kind("const"), Eq(qualifier));
  EXPECT_THAT(get_kind("volatile"), Eq(qualifier));
  EXPECT_THAT(get_kind("static"), Eq(qualifier));
  EXPECT_THAT(get_kind("*"), Eq(qualifier));
  EXPECT_THAT(get_kind("extern"), Eq(qualifier));
  EXPECT_THAT(get_kind("unsigned"), Eq(qualifier));
  EXPECT_THAT(get_kind("restrict"), Eq(qualifier));
  EXPECT_THAT(get_kind("atomic"), Eq(qualifier));
  EXPECT_THAT(get_kind("inline"), Eq(qualifier));
}

struct KindCheckerTest : public TestWithParam<std::string> {};

const std::size_t typenum = sizeof(types) / sizeof(char *);
std::vector<std::string> all_types;
std::vector<std::string> make_all_types() {
  for (std::size_t i = 0; i < typenum; i++) {
    all_types.push_back(types[i]);
  }
  return all_types;
}

TEST_P(KindCheckerTest, GetKindTypes) {
  std::string input = GetParam();
  EXPECT_THAT(get_kind(input.c_str()), Eq(type));
}

INSTANTIATE_TEST_CASE_P(ProvideTypes, KindCheckerTest,
                        testing::ValuesIn(make_all_types()));

TEST(StringManipulateSuite, GetArrayLength) {
  EXPECT_THAT(get_kind("42"), Eq(length));
}

TEST(StringManipulateSuite, GetKindIdentifiers) {
  EXPECT_THAT(get_kind(" myvar "), Eq(identifier));
  EXPECT_THAT(get_kind(" myvar\n"), Eq(identifier));
  EXPECT_THAT(get_kind(" myvar;"), Eq(identifier));
}

struct TokenizerSuite : public Test {
  TokenizerSuite() { initialize_parser(&parser); }
  struct token this_token;
  struct parser_props parser;
};

TEST_F(TokenizerSuite, Empty) {
  char input[] = "";
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(0));
  EXPECT_THAT(this_token.string, IsEmpty());
  EXPECT_THAT(this_token.kind, Eq(invalid));
  EXPECT_THAT(parser.num_identifiers, Eq(0));
  EXPECT_THAT(parser.have_type, IsFalse());
  EXPECT_THAT(parser.ident.array_dimensions[0], Eq(0));
}

TEST_F(TokenizerSuite, SimpleType) {
  char input[] = "int";
  // There is only one token, so it is strlen(input) long.
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(strlen(input)));
  EXPECT_THAT(this_token.string, StrEq("int"));
  EXPECT_THAT(this_token.kind, Eq(type));
  EXPECT_THAT(parser.have_type, IsTrue());
}

TEST_F(TokenizerSuite, IncludesPtr) {
  char input[] = "int*";
  // The first token is 3 chars long.
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(3));
  EXPECT_THAT(this_token.string, StrEq("int"));
  EXPECT_THAT(this_token.kind, Eq(type));
  EXPECT_THAT(parser.have_type, IsTrue());
}

TEST_F(TokenizerSuite, SimpleQualifier) {
  char input[] = "const int";
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(5));
  EXPECT_THAT(this_token.string, StrEq("const"));
  EXPECT_THAT(this_token.kind, Eq(qualifier));
  EXPECT_THAT(parser.num_identifiers, Eq(0));
}

// Since the parser does not move past the initial space, it not included in the
// returned count.
TEST_F(TokenizerSuite, TrailingWhitespace) {
  char input[] = "int    ";
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(3));
  EXPECT_THAT(this_token.string, StrEq("int"));
  EXPECT_THAT(this_token.kind, Eq(type));
  EXPECT_THAT(parser.have_type, IsTrue());
}

// Since the parser moved past the initial space, it is included in the returned
// offset value.
TEST_F(TokenizerSuite, LeadingWhitespace) {
  char input[] = " int";
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(4));
  EXPECT_THAT(this_token.string, StrEq("int"));
  EXPECT_THAT(this_token.kind, Eq(type));
  EXPECT_THAT(parser.have_type, IsTrue());
}

TEST_F(TokenizerSuite, IsArray) {
  char input[] = "val[]";
  parser.have_type = true;
  // Array is detected, but the brackets are not part of the token.
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(3));
  EXPECT_THAT(this_token.string, StrEq("val"));
  EXPECT_THAT(this_token.kind, Eq(identifier));
  EXPECT_THAT(parser.ident.array_dimensions[0], Eq(1));
}

TEST_F(TokenizerSuite, IsArrayWithLength) {
  char input[] = "val[42]";
  parser.have_type = true;
  // Array is detected, but the brackets are not part of the token.
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(3));
  EXPECT_THAT(this_token.string, StrEq("val"));
  EXPECT_THAT(this_token.kind, Eq(identifier));
  EXPECT_THAT(parser.ident.array_dimensions[0], Eq(1));
}

TEST_F(TokenizerSuite, IsOnlyArrayLength) {
  // load_stack() skips over leading '['.
  char input[] = "5555]";
  struct identifier_props ident;
  initialize_identifier(&ident);
  ident.array_dimensions[0] = 1;
  parser.ident = ident;
  parser.num_identifiers = 1;
  parser.have_type = true;
  // Parsing stops at last numeric character but tokenoffset advances past ']'.
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(strlen(input)));
  EXPECT_THAT(this_token.string, StrEq("5555"));
  EXPECT_THAT(this_token.kind, Eq(length));
}

TEST_F(TokenizerSuite, HasUnderscore) {
  parser.have_type = true;
  char input[] = "first_val";
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(9));
  EXPECT_THAT(this_token.string, StrEq("first_val"));
  EXPECT_THAT(this_token.kind, Eq(identifier));
}

TEST_F(TokenizerSuite, IgnoreUnallowedLeadingCharsNoType) {
  parser.have_type = true;
  char input[] = "5fasdf";
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(0));
}

TEST_F(TokenizerSuite, IgnoreAllowedFollowingCharsNoType) {
  char input[] = "has_32bit_inodes";
  parser.have_type = true;
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(strlen(input)));
  EXPECT_THAT(this_token.string, StrEq(input));
  EXPECT_THAT(this_token.kind, Eq(identifier));
}

TEST_F(TokenizerSuite, IgnoreUnallowedCharsStdintNoType) {
  char input[] = "uint32_t";
  EXPECT_THAT(gettoken(&parser, input, &this_token), strlen(input));
  EXPECT_THAT(this_token.string, StrEq(input));
  EXPECT_THAT(this_token.kind, Eq(type));
}

TEST_F(TokenizerSuite, IgnoreUnallowedCharsHasType) {
  parser.have_type = true;
  char input[] = "f&asdf";
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(0));
  EXPECT_THAT(this_token.kind, Eq(invalid));
}

TEST_F(TokenizerSuite, IgnoreUnallowedCharsHasTypeBadFirst) {
  parser.have_type = true;
  char input[] = "2fasdf";
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(0));
  EXPECT_THAT(strlen(this_token.string), Eq(0));
  EXPECT_THAT(kind_names[this_token.kind], StrEq("invalid"));
}

// '2' is an allowed type character, but ']' is not.
TEST_F(TokenizerSuite, IgnoreUnallowedCharsNoTypeHasDelimIsNotArray) {
  char input[] = "2]fasdf";
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(1));
  EXPECT_THAT(strlen(this_token.string), Eq(1));
  EXPECT_THAT(kind_names[this_token.kind], StrEq("invalid"));
}

// '2' is an allowed type character, but ']' is not.
TEST_F(TokenizerSuite, IgnoreUnallowedCharsHasTypeHasDelimIsNotArray) {
  parser.have_type = true;
  char input[] = "2]fasdf";
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(0));
  EXPECT_THAT(strlen(this_token.string), Eq(0));
  EXPECT_THAT(kind_names[this_token.kind], StrEq("invalid"));
}

// Without ']', if we have a type, ']' is unallowed.
TEST_F(TokenizerSuite, IgnoreUnallowedCharsNoDelimIsArray) {
  parser.have_type = true;
  parser.ident.array_dimensions[0] = 1;
  char input[] = "2fasdf";
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(0));
  EXPECT_THAT(strlen(this_token.string), Eq(0));
  EXPECT_THAT(kind_names[this_token.kind], StrEq("invalid"));
}

TEST_F(TokenizerSuite, IgnoreUnallowedCharsHasDelimIsArray) {
  struct identifier_props ident;
  initialize_identifier(&ident);
  ident.array_dimensions[0] = 1;
  parser.ident = ident;
  parser.have_type = true;
  parser.num_identifiers = 1;
  char input[] = "123456]fasdf";
  // Parsing stops at last numeric character but tokenoffset advances past ']'.
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(strlen("123456]")));
  EXPECT_THAT(strlen(this_token.string), Eq(strlen("123456")));
  EXPECT_THAT(this_token.string, StrEq("123456"));
  EXPECT_THAT(kind_names[this_token.kind], StrEq("length"));
}

// An expression which has no type when processing encounters the identifier is
// ill-formed.
TEST_F(TokenizerSuite, IgnoreUnallowedCharsNoTypeIsArray) {
  struct identifier_props ident;
  initialize_identifier(&ident);
  ident.array_dimensions[0] = 1;
  parser.ident = ident;
  parser.num_identifiers = 1;
  char input[] = "2fasdf";
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(0));
  EXPECT_THAT(strlen(this_token.string), Eq(0));
  EXPECT_THAT(kind_names[this_token.kind], StrEq("invalid"));
}

TEST_F(TokenizerSuite, DoNotElideLeadingUnderscore) {
  parser.have_type = true;
  char input[] = "__val";
  EXPECT_THAT(gettoken(&parser, input, &this_token), Eq(5));
  EXPECT_THAT(this_token.string, StrEq("__val"));
  EXPECT_THAT(this_token.kind, Eq(identifier));
}

TEST_F(TokenizerSuite, PushEmptyStack) {
  struct token token0{type, "int"};
  EXPECT_THAT(parser.stacklen, Eq(0));
  push_stack(&parser, &token0);
  EXPECT_THAT(parser.stack[0].kind, Eq(type));
  EXPECT_THAT(parser.stack[0].string, StrEq("int"));
  EXPECT_THAT(parser.stacklen, Eq(1));
}

TEST_F(TokenizerSuite, Push2ndElement) {
  EXPECT_THAT(parser.stacklen, Eq(0));
  struct token token0{type, "int"};
  push_stack(&parser, &token0);
  struct token token1{qualifier, "const"};
  push_stack(&parser, &token1);
  EXPECT_THAT(parser.stack[0].kind, Eq(type));
  EXPECT_THAT(parser.stack[0].string, StrEq("int"));
  EXPECT_THAT(parser.stack[1].kind, Eq(qualifier));
  EXPECT_THAT(parser.stack[1].string, StrEq("const"));
  EXPECT_THAT(parser.stacklen, Eq(2));
}

// c_str() and unique_ptr.get() are both r-values.
TEST(HandleTrailingDelimSuite, OnlyDelim) {
  _cleanup_(freep) char *output = (char *)malloc(MAXTOKENLEN);
  char input[MAXTOKENLEN];
  strlcpy(input, ")", 2);
  EXPECT_THAT(tokenize_function_params(&output, &input[0], ')'), IsTrue());
}

TEST(HandleTrailingDelimSuite, DelimWithSpaces) {
  _cleanup_(freep) char *output = (char *)malloc(MAXTOKENLEN);
  char input[MAXTOKENLEN];
  strlcpy(input, "struct node *next; } ", strlen("struct node *next; } ") + 1);
  EXPECT_THAT(tokenize_struct_params(&output, &input[0], '}'), IsTrue());
}

/* finish_token() observes "enum " and sets parser.is_enum = true. */
TEST(CheckForEnumerators, WellFormedSimple) {
  struct parser_props parser;
  initialize_parser(&parser);
  const char *offset_decl = "State state";
  initialize_parser(&parser);
  parser.is_enum = true;
  EXPECT_THAT(check_for_enum_constants(&parser, offset_decl), IsTrue());
  EXPECT_THAT(parser.has_enum_constants, IsFalse());
}

TEST(CheckForEnumerators, WellFormedEnumerators) {
  struct parser_props parser;
  initialize_parser(&parser);
  const char *offset_decl = "State state { SOLID, LIQUID}";
  initialize_parser(&parser);
  parser.is_enum = true;
  EXPECT_THAT(check_for_enum_constants(&parser, offset_decl), IsTrue());
  EXPECT_THAT(parser.has_enum_constants, IsTrue());
}

TEST(CheckForEnumerators, MismatchedDelims) {
  struct parser_props parser;
  initialize_parser(&parser);
  const char *offset_decl = "State state {";
  initialize_parser(&parser);
  parser.is_enum = true;
  EXPECT_THAT(check_for_enum_constants(&parser, offset_decl), IsFalse());
  EXPECT_THAT(parser.has_enum_constants, IsFalse());
}

TEST(ElideAssignments, NoEquals) {
  const char *probe = "enum State state;";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq(probe));
}

TEST(ElideAssignments, OneEnumConstantNoAssignment) {
  const char *probe = "enum State state {GAS};";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq(probe));
}

TEST(ElideAssignments, OneEnumConstantNoIdentifierNoAssignment) {
  const char *probe = "enum State {GAS};";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq(probe));
}

TEST(ElideAssignments, OneEnumConstantNoIdentifierOneAssignment) {
  const char *probe = "enum State {GAS=1};";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("enum State {GAS};"));
}

TEST(ElideAssignments, OneEnumConstantWithIdentifierOneAssignment) {
  const char *probe = "enum State state {GAS=1};";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("enum State state {GAS};"));
}

TEST(ElideAssignments, TwoEnumConstantNoIdentifierTwoConstantsOneAssignment) {
  const char *probe = "enum State {GAS=1,LIQUID};";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("enum State {GAS,LIQUID};"));
}

TEST(ElideAssignments,
     TwoEnumConstantNoIdentifierTwoConstantsOneAssignmentWhitespace) {
  const char *probe = "enum State { GAS=1 , LIQUID };";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("enum State { GAS, LIQUID };"));
}

TEST(ElideAssignments,
     TwoEnumConstantNoIdentifierTwoConstantsTrailingAssignment) {
  const char *probe = "enum State {GAS,LIQUID=3};";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("enum State {GAS,LIQUID};"));
}

TEST(ElideAssignments,
     ThreeEnumConstantNoIdentifierTwoConstantsMiddleAssignment) {
  const char *probe = "enum State {GAS,LIQUID=3,SOLID};";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("enum State {GAS,LIQUID,SOLID};"));
}

TEST(ElideAssignments, TwoEnumConstantsNoIdentifierSpaceAfterComma) {
  const char *probe = "enum State {GAS,LIQUID ,};";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq(probe));
}

TEST(ElideAssignments, TwoEnumConstantsNoIdentifierSpaceAfterFirstComma) {
  const char *probe = "enum State {GAS, LIQUID=3};";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("enum State {GAS, LIQUID};"));
}

TEST(ElideAssignments, TwoEnumConstantsNoIdentifierSpaceBeforeFirstComma) {
  const char *probe = "enum State {GAS=2 ,LIQUID,};";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("enum State {GAS,LIQUID,};"));
}

TEST(ElideAssignments, TwoEnumConstantsNoIdentifierSpaceBeforeSecondComma) {
  const char *probe = "enum State {GAS,LIQUID=2 ,};";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("enum State {GAS,LIQUID,};"));
}

TEST(ElideAssignments, ThreeEnumConstantsNoIdentifierSpaceBeforeComma) {
  const char *probe = "enum State {GAS,LIQUID=3 ,SOLID};";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("enum State {GAS,LIQUID,SOLID};"));
}

TEST(ElideAssignments, ThreeEnumConstantsWihIdentifierSpaceBeforeComma) {
  const char *probe = "enum State state {GAS,LIQUID=3 ,SOLID};";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("enum State state {GAS,LIQUID,SOLID};"));
}

TEST(ElideAssignments, DeclaratorEnumListAssignmentFirst) {
  const char *probe = "enum State fuel=LIQUID, exhaust;";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("enum State fuel, exhaust;"));
}

TEST(ElideAssignments, DeclaratorEnumListAssignmentMiddle) {
  const char *probe = "enum State fuel, exhaust=GAS, filter;";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("enum State fuel, exhaust, filter;"));
}

TEST(ElideAssignments, DeclaratorEnumListAssignmentLast) {
  const char *probe = "enum State fuel, exhaust=GAS;";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("enum State fuel, exhaust"));
}

TEST(ElideAssignments, DeclaratorListIntAssignmentFirst) {
  const char *probe = "int a=2, b;";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("int a, b;"));
}

TEST(ElideAssignments, DeclaratorListIntAssignmentLast) {
  const char *probe = "int a, b=2;";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("int a, b;"));
}

TEST(ElideAssignments, DeclaratorListIntAssignmentMiddle) {
  const char *probe = "int a, b=2, c;";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("int a, b, c;"));
}

TEST(ElideAssignments, DeclaratorListIntAssignmentAll) {
  const char *probe = "int a=1, b=2, c=3;";
  _cleanup_(freep) char *input = (char *)malloc(strlen(probe) + 1);
  strlcpy(input, probe, strlen(probe) + 1);
  elide_assignments(&input);
  EXPECT_THAT(input, StrEq("int a, b, c;"));
}

TEST(ParensMatch, SimpleCase) {
  const char *probe = "int (*ap)[2] = &a;";
  size_t pair_count = 0;
  EXPECT_THAT(parens_match(probe, &pair_count), IsTrue());
  EXPECT_THAT(pair_count, Eq(1));
}

TEST(ParensMatch, NoOpener) {
  const char *probe = "int *ap)[2] = &a;";
  size_t pair_count = 0;
  EXPECT_THAT(parens_match(probe, &pair_count), IsFalse());
  EXPECT_THAT(pair_count, Eq(0));
}

TEST(ParensMatch, NoCloser) {
  const char *probe = "int (*ap[2] = &a;";
  size_t pair_count = 0;
  EXPECT_THAT(parens_match(probe, &pair_count), IsFalse());
  EXPECT_THAT(pair_count, Eq(0));
}

TEST(ParensMatch, CountMatchesWrongOrder) {
  const char *probe = "int )*ap([2] = &a;";
  size_t pair_count = 0;
  EXPECT_THAT(parens_match(probe, &pair_count), IsFalse());
  EXPECT_THAT(pair_count, Eq(0));
}

TEST(ParensMatch, Nested) {
  const char *probe = "(int ((*ap)[2])) = &a;";
  size_t pair_count = 0;
  EXPECT_THAT(parens_match(probe, &pair_count), IsTrue());
  EXPECT_THAT(pair_count, Eq(3));
}

TEST(ParensMatch, NestedWrongOrder) {
  const char *probe = "int ()*ap)[2] = &a;";
  size_t pair_count = 0;
  EXPECT_THAT(parens_match(probe, &pair_count), IsFalse());
  EXPECT_THAT(pair_count, Eq(0));
}

TEST(ParensMatch, NewScopeBrace) {
  const char *probe = "struct nodelist (*node)[2] { int (*payload)[2]; };";
  size_t pair_count = 0;
  EXPECT_THAT(parens_match(probe, &pair_count), IsTrue());
  EXPECT_THAT(pair_count, Eq(1));
}

TEST(ParensMatch, NewScopeArray) {
  const char *probe = "struct nodelist (*node[2)];";
  size_t pair_count = 0;
  EXPECT_THAT(parens_match(probe, &pair_count), IsFalse());
  EXPECT_THAT(pair_count, Eq(0));
}

bool reset_stream_is_ok(FILE *stream) {
  if (fflush(stream) || fseek(stream, 0, SEEK_SET)) {
    return false;
  }
  if (feof(stream) || ferror(stream)) {
    return false;
  }
  return true;
}

TEST(CheckForDeclaratorListTest, OneDeclarator) {
  struct parser_props parser;
  initialize_parser(&parser);
  const char *user_input = "double hash[4]";
  check_for_declarator_list(&parser, user_input);
  EXPECT_THAT(parser.is_declarator_list, IsFalse());
}

TEST(CheckForDeclaratorListTest, TwoDeclarators) {
  struct parser_props parser;
  initialize_parser(&parser);
  const char *user_input = "double hash[4], sum";
  check_for_declarator_list(&parser, user_input);
  EXPECT_THAT(parser.is_declarator_list, IsTrue());
}

TEST(CheckForDeclaratorListTest, Function) {
  struct parser_props parser;
  initialize_parser(&parser);
  const char *user_input = "double hash(uint64_t seed, const char *key)";
  check_for_declarator_list(&parser, user_input);
  EXPECT_THAT(parser.is_declarator_list, IsFalse());
}

TEST(CheckForDeclaratorListTest, DeclaratorAndFunctionLast) {
  struct parser_props parser;
  initialize_parser(&parser);
  const char *user_input =
      "double sum, hash(uint64_t seed, const char *key, uint8_t flags)";
  check_for_declarator_list(&parser, user_input);
  EXPECT_THAT(parser.is_declarator_list, IsTrue());
}

TEST(CheckForDeclaratorListTest, DeclaratorAndFunctionFirst) {
  struct parser_props parser;
  initialize_parser(&parser);
  const char *user_input =
      "double hash(uint64_t seed, const char *key, uint8_t flags), sum";
  check_for_declarator_list(&parser, user_input);
  EXPECT_THAT(parser.is_declarator_list, IsTrue());
}

TEST(CheckForDeclaratorListTest, FunctionPtr) {
  struct parser_props parser;
  initialize_parser(&parser);
  const char *user_input = "int (*open) (struct inode *blk, struct file *dir);";
  check_for_declarator_list(&parser, user_input);
  EXPECT_THAT(parser.is_declarator_list, IsFalse());
}

TEST(CheckForDeclaratorListTest, Enum) {
  struct parser_props parser;
  initialize_parser(&parser);
  const char *user_input = "enum State {GAS, LIQUID}";
  check_for_declarator_list(&parser, user_input);
  EXPECT_THAT(parser.is_declarator_list, IsFalse());
}

TEST(CheckForDeclaratorListTest, Bitfields) {
  struct parser_props parser;
  initialize_parser(&parser);
  const char *user_input = "bool rx_support:1, tx_support:1;";
  check_for_declarator_list(&parser, user_input);
  EXPECT_THAT(parser.is_declarator_list, IsTrue());
}

/*
 * Insure that an array length which appears above its associated identifier on
 * the stack is reordered below it.
 * Here, the input is "uint64_t *entry[7][]";
 */
TEST(ReorderArrayLengthsTest, SimpleCase) {
  struct parser_props parser;
  initialize_parser(&parser);
  parser.num_identifiers = 1;
  parser.ident.array_dimensions[0] = 2;
  parser.ident.array_lengths[0] = 1;
  parser.ident.last_dimension[0] = UNSPECIFIED;
  parser.stacklen = 4;
  parser.stack[0].kind = type;
  strlcpy(parser.stack[0].string, "uint64_t", strlen("uint64_t") + 1);
  parser.stack[1].kind = qualifier;
  strlcpy(parser.stack[1].string, "*", 2);
  parser.stack[2].kind = identifier;
  strlcpy(parser.stack[2].string, "entry", strlen("entry") + 1);
  parser.stack[3].kind = length;
  strlcpy(parser.stack[3].string, "7", 2);
  reorder_array_identifier_and_lengths(&parser);
  ASSERT_THAT(parser.num_identifiers, Eq(1));
  EXPECT_THAT(parser.stacklen, Eq(4));
  EXPECT_THAT(parser.stack[2].kind, Eq(length));
  EXPECT_THAT(parser.stack[2].string, StrEq("7"));
  EXPECT_THAT(parser.stack[3].kind, Eq(identifier));
  EXPECT_THAT(parser.stack[3].string, StrEq("entry"));
}

/*
 * Here, the input is "uint64_t *index, entry[7][]";
 */
TEST(ReorderArrayLengthsTest, DeclaratorListWithArrayLast) {
  struct parser_props parser;
  initialize_parser(&parser);
  parser.num_identifiers = 2;
  parser.ident.array_dimensions[1] = 2;
  parser.ident.array_lengths[1] = 1;
  parser.ident.last_dimension[1] = UNSPECIFIED;
  parser.stacklen = 5;
  parser.stack[0].kind = type;
  strlcpy(parser.stack[0].string, "uint64_t", strlen("uint64_t") + 1);
  parser.stack[1].kind = identifier;
  strlcpy(parser.stack[1].string, "index", strlen("index") + 1);
  parser.stack[2].kind = qualifier;
  strlcpy(parser.stack[2].string, "*", 2);
  parser.stack[3].kind = identifier;
  strlcpy(parser.stack[3].string, "entry", strlen("entry") + 1);
  parser.stack[4].kind = length;
  strlcpy(parser.stack[4].string, "7", 2);
  std::cout << "Before reorder_array_identifier_and_lengths()" << std::endl;
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  reorder_array_identifier_and_lengths(&parser);
  std::cout << "After reorder_array_identifier_and_lengths()" << std::endl;
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  ASSERT_THAT(parser.num_identifiers, Eq(2));
  EXPECT_THAT(parser.stacklen, Eq(5));
  EXPECT_THAT(parser.stack[3].kind, Eq(length));
  EXPECT_THAT(parser.stack[3].string, StrEq("7"));
  EXPECT_THAT(parser.stack[4].kind, Eq(identifier));
  EXPECT_THAT(parser.stack[4].string, StrEq("entry"));
}

/*
 * Here, the input is "uint64_t entry[7][], *index";
 */
TEST(ReorderArrayLengthsTest, DeclaratorListWithArrayFirst) {
  struct parser_props parser;
  initialize_parser(&parser);
  parser.num_identifiers = 2;
  parser.ident.array_dimensions[0] = 2;
  parser.ident.array_lengths[0] = 1;
  parser.ident.last_dimension[1] = UNSPECIFIED;
  parser.stacklen = 5;
  parser.stack[0].kind = type;
  strlcpy(parser.stack[0].string, "uint64_t", strlen("uint64_t") + 1);
  parser.stack[1].kind = identifier;
  strlcpy(parser.stack[1].string, "entry", strlen("entry") + 1);
  parser.stack[2].kind = length;
  strlcpy(parser.stack[2].string, "7", 2);
  parser.stack[3].kind = qualifier;
  strlcpy(parser.stack[3].string, "*", 2);
  parser.stack[4].kind = identifier;
  strlcpy(parser.stack[4].string, "index", strlen("index") + 1);
  std::cout << "Before reorder_array_identifier_and_lengths()" << std::endl;
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  reorder_array_identifier_and_lengths(&parser);
  std::cout << "After reorder_array_identifier_and_lengths()" << std::endl;
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  ASSERT_THAT(parser.num_identifiers, Eq(2));
  EXPECT_THAT(parser.stacklen, Eq(5));
  EXPECT_THAT(parser.stack[1].kind, Eq(length));
  EXPECT_THAT(parser.stack[1].string, StrEq("7"));
  EXPECT_THAT(parser.stack[2].kind, Eq(identifier));
  EXPECT_THAT(parser.stack[2].string, StrEq("entry"));
}

/*
 * Here, the input is "uint64_t target, entry[7][], *index";
 */
TEST(ReorderArrayLengthsTest, DeclaratorListWithArrayMiddle) {
  struct parser_props parser;
  initialize_parser(&parser);
  parser.num_identifiers = 3;
  parser.ident.array_dimensions[1] = 2;
  parser.ident.array_lengths[1] = 1;
  parser.ident.last_dimension[1] = UNSPECIFIED;
  parser.stacklen = 6;
  parser.stack[0].kind = type;
  strlcpy(parser.stack[0].string, "uint64_t", strlen("uint64_t") + 1);
  parser.stack[1].kind = identifier;
  strlcpy(parser.stack[1].string, "target", strlen("target") + 1);
  parser.stack[2].kind = identifier;
  strlcpy(parser.stack[2].string, "entry", strlen("entry") + 1);
  parser.stack[3].kind = length;
  strlcpy(parser.stack[3].string, "7", 2);
  parser.stack[4].kind = qualifier;
  strlcpy(parser.stack[4].string, "*", 2);
  parser.stack[5].kind = identifier;
  strlcpy(parser.stack[5].string, "index", strlen("index") + 1);
  std::cout << "Before reorder_array_identifier_and_lengths()" << std::endl;
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  reorder_array_identifier_and_lengths(&parser);
  std::cout << "After reorder_array_identifier_and_lengths()" << std::endl;
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  ASSERT_THAT(parser.num_identifiers, Eq(3));
  EXPECT_THAT(parser.stacklen, Eq(6));
  EXPECT_THAT(parser.stack[2].kind, Eq(length));
  EXPECT_THAT(parser.stack[2].string, StrEq("7"));
  EXPECT_THAT(parser.stack[3].kind, Eq(identifier));
  EXPECT_THAT(parser.stack[3].string, StrEq("entry"));
}

/*
 * Here, the input is "uint64_t target, entry[7][4], *index";
 */
TEST(ReorderArrayLengthsTest, DeclaratorListWithArrayMiddleMultipleLengths) {
  struct parser_props parser;
  initialize_parser(&parser);
  parser.num_identifiers = 3;
  parser.ident.array_dimensions[1] = 2;
  parser.ident.array_lengths[1] = 2;
  parser.ident.last_dimension[1] = SPECIFIED;
  parser.stacklen = 7;
  parser.stack[0].kind = type;
  strlcpy(parser.stack[0].string, "uint64_t", strlen("uint64_t") + 1);
  parser.stack[1].kind = identifier;
  strlcpy(parser.stack[1].string, "target", strlen("target") + 1);
  parser.stack[2].kind = identifier;
  strlcpy(parser.stack[2].string, "entry", strlen("entry") + 1);
  parser.stack[3].kind = length;
  strlcpy(parser.stack[3].string, "7", 2);
  parser.stack[4].kind = length;
  strlcpy(parser.stack[4].string, "4", 2);
  parser.stack[5].kind = qualifier;
  strlcpy(parser.stack[5].string, "*", 2);
  parser.stack[6].kind = identifier;
  strlcpy(parser.stack[6].string, "index", strlen("index") + 1);
  std::cout << "Before reorder_array_identifier_and_lengths()" << std::endl;
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  reorder_array_identifier_and_lengths(&parser);
  std::cout << "After reorder_array_identifier_and_lengths()" << std::endl;
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  ASSERT_THAT(parser.num_identifiers, Eq(3));
  EXPECT_THAT(parser.stacklen, Eq(7));
  EXPECT_THAT(parser.stack[2].kind, Eq(length));
  EXPECT_THAT(parser.stack[2].string, StrEq("4"));
  EXPECT_THAT(parser.stack[3].kind, Eq(length));
  EXPECT_THAT(parser.stack[3].string, StrEq("7"));
  EXPECT_THAT(parser.stack[4].kind, Eq(identifier));
  EXPECT_THAT(parser.stack[4].string, StrEq("entry"));
}

/*
 * Here, the input is "uint64_t target[1], entry, *index[2]";
 */
TEST(ReorderArrayLengthsTest, DeclaratorListWithArrayFirstAndLast) {
  struct parser_props parser;
  initialize_parser(&parser);
  parser.num_identifiers = 3;
  parser.ident.array_dimensions[0] = 1;
  parser.ident.array_lengths[0] = 1;
  parser.ident.last_dimension[0] = SPECIFIED;
  parser.ident.array_dimensions[2] = 1;
  parser.ident.array_lengths[2] = 1;
  parser.ident.last_dimension[2] = SPECIFIED;
  parser.stacklen = 7;
  parser.stack[0].kind = type;
  strlcpy(parser.stack[0].string, "uint64_t", strlen("uint64_t") + 1);
  parser.stack[1].kind = identifier;
  strlcpy(parser.stack[1].string, "target", strlen("target") + 1);
  parser.stack[2].kind = length;
  strlcpy(parser.stack[2].string, "1", 2);
  parser.stack[3].kind = identifier;
  strlcpy(parser.stack[3].string, "entry", strlen("entry") + 1);
  parser.stack[4].kind = qualifier;
  strlcpy(parser.stack[4].string, "*", 2);
  parser.stack[5].kind = identifier;
  strlcpy(parser.stack[5].string, "index", strlen("index") + 1);
  parser.stack[6].kind = length;
  strlcpy(parser.stack[6].string, "2", 2);
  std::cout << "Before reorder_array_identifier_and_lengths()" << std::endl;
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  reorder_array_identifier_and_lengths(&parser);
  std::cout << "After reorder_array_identifier_and_lengths()" << std::endl;
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  ASSERT_THAT(parser.num_identifiers, Eq(3));
  EXPECT_THAT(parser.stacklen, Eq(7));
  EXPECT_THAT(parser.stack[1].kind, Eq(length));
  EXPECT_THAT(parser.stack[1].string, StrEq("1"));
  EXPECT_THAT(parser.stack[2].kind, Eq(identifier));
  EXPECT_THAT(parser.stack[2].string, StrEq("target"));
  EXPECT_THAT(parser.stack[5].kind, Eq(length));
  EXPECT_THAT(parser.stack[5].string, StrEq("2"));
  EXPECT_THAT(parser.stack[6].kind, Eq(identifier));
  EXPECT_THAT(parser.stack[6].string, StrEq("index"));
}

/*
 * Here, the input is "uint64_t target[1][], entry, *index[2][3]";
 */
TEST(ReorderArrayLengthsTest,
     DeclaratorListWithArrayFirstAndLastMultipleLengths) {
  struct parser_props parser;
  initialize_parser(&parser);
  parser.num_identifiers = 3;
  parser.ident.array_dimensions[0] = 2;
  parser.ident.array_lengths[0] = 1;
  parser.ident.last_dimension[0] = UNSPECIFIED;
  parser.ident.array_dimensions[2] = 2;
  parser.ident.array_lengths[2] = 2;
  parser.ident.last_dimension[2] = SPECIFIED;
  parser.stacklen = 8;
  parser.stack[0].kind = type;
  strlcpy(parser.stack[0].string, "uint64_t", strlen("uint64_t") + 1);
  parser.stack[1].kind = identifier;
  strlcpy(parser.stack[1].string, "target", strlen("target") + 1);
  parser.stack[2].kind = length;
  strlcpy(parser.stack[2].string, "1", 2);
  parser.stack[3].kind = identifier;
  strlcpy(parser.stack[3].string, "entry", strlen("entry") + 1);
  parser.stack[4].kind = qualifier;
  strlcpy(parser.stack[4].string, "*", 2);
  parser.stack[5].kind = identifier;
  strlcpy(parser.stack[5].string, "index", strlen("index") + 1);
  parser.stack[6].kind = length;
  strlcpy(parser.stack[6].string, "2", 2);
  parser.stack[7].kind = length;
  strlcpy(parser.stack[7].string, "3", 2);
  std::cout << "Before reorder_array_identifier_and_lengths()" << std::endl;
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  reorder_array_identifier_and_lengths(&parser);
  std::cout << "After reorder_array_identifier_and_lengths()" << std::endl;
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  ASSERT_THAT(parser.num_identifiers, Eq(3));
  EXPECT_THAT(parser.stacklen, Eq(8));
  EXPECT_THAT(parser.stack[1].kind, Eq(length));
  EXPECT_THAT(parser.stack[1].string, StrEq("1"));
  EXPECT_THAT(parser.stack[2].kind, Eq(identifier));
  EXPECT_THAT(parser.stack[2].string, StrEq("target"));
  EXPECT_THAT(parser.stack[5].kind, Eq(length));
  EXPECT_THAT(parser.stack[5].string, StrEq("3"));
  EXPECT_THAT(parser.stack[6].kind, Eq(length));
  EXPECT_THAT(parser.stack[6].string, StrEq("2"));
  EXPECT_THAT(parser.stack[7].kind, Eq(identifier));
  EXPECT_THAT(parser.stack[7].string, StrEq("index"));
}

struct ParserSuite : public Test {
  ParserSuite() : fake_stdout(tmpfile()), fake_stderr(tmpfile()) {
    this_token.kind = invalid;
    memset(this_token.string, '\0', MAXTOKENLEN);
    initialize_parser(&parser);
    set_test_streams(&parser, fake_stdout, fake_stderr);
  }

  ~ParserSuite() override {
    fclose(fake_stdout);
    fclose(fake_stderr);
  }
  bool StdoutMatches(const std::string &expected) {
    // Cannot have an assertion in a googletest function which returns a value,
    // as then the function returns the wrong kind of value.
    // cdecl_testsuite.cc:216:5: error: void value not ignored as it ought to be
    //  216 |     ASSERT_THAT(fflush(fake_stdout), Gt(0));
    if (!reset_stream_is_ok(fake_stdout)) {
      return false;
    }
    // If the stream doesn't contain the requested number of bytes, fread()
    // reads nothing and returns 0.
    // std::size_t num_read = fread(output_str, MAXTOKENLEN -1 , 1,
    // fake_stdout);
    size_t buffer_size = 0;
    // Cannot call std::getline() since there is no way to turn FILE* into a C++
    // stream.
    std::vector<std::string> stack_contents{};
    while (getline(&out_str, &buffer_size, fake_stdout) > 0) {
      stack_contents.push_back(std::string{out_str});
    }
    if (stack_contents.empty()) {
      std::cerr << "Unable to read stack: " << strerror(errno) << std::endl;
      return false;
    }
    for (const std::string &printed : stack_contents) {
      if (std::string::npos != printed.find(expected)) {
        free(out_str);
        return true;
      }
    }
    free(out_str);
    return false;
  }
  bool StderrMatches(const std::string &expected) {
    if (!reset_stream_is_ok(fake_stderr)) {
      return false;
    }
    // If the stream doesn't contain the requested number of bytes, fread()
    // reads nothing and returns 0.
    // std::size_t num_read = fread(output_str, MAXTOKENLEN -1 , 1,
    // fake_stdout);
    size_t buffer_size = 0;
    // Cannot call std::getline() since there is no way to turn FILE* into a C++
    // stream.
    std::vector<std::string> stack_contents{};
    while (getline(&err_str, &buffer_size, fake_stderr) > 0) {
      stack_contents.push_back(std::string{err_str});
    }
    if (stack_contents.empty()) {
      std::cerr << "Unable to read stack: " << strerror(errno) << std::endl;
      return false;
    }
    for (const std::string &printed : stack_contents) {
      if (std::string::npos != printed.find(expected)) {
        free(err_str);
        return true;
      }
    }
    free(err_str);
    return false;
  }
  struct parser_props parser;
  FILE *fake_stdout;
  FILE *fake_stderr;
  // The following causes a memory leak:
  // char* output_str = (char*)malloc(MAXTOKENLEN);
  //
  // The reason is that getline() changes the address of output_str.  One can
  // save the initial value of output_str and free() that, but memory which
  // glibc allocated will still leak:
  // ==2131242==ERROR: LeakSanitizer: detected memory leaks
  // Direct leak of 120 byte in 1 object allocated from:
  // #0 0x7f8587cf4c57 in malloc
  // ../../../../src/libsanitizer/asan/asan_malloc_linux.cpp:69 #1
  // 0x7f8586e896dd in __GI___getdelim libio/iogetdelim.c:65
  char *out_str;
  char *err_str;
  struct token this_token;
};

TEST_F(ParserSuite, Truncation) {
  char *token = (char *)malloc(MAXTOKENLEN);
  strlcpy(token, "int x;", MAXTOKENLEN);
  EXPECT_THAT(truncate_input(&token, &parser), IsTrue());
  // Checking strlen() assures that the result is NULL-terminated.
  EXPECT_THAT(strlen(token), Eq(5));
  EXPECT_THAT(token, StrEq("int x"));

  memset(token, '\0', MAXTOKENLEN);
  strlcpy(token, "int x   ;", MAXTOKENLEN);
  EXPECT_THAT(truncate_input(&token, &parser), IsTrue());
  EXPECT_THAT(strlen(token), Eq(5));
  EXPECT_THAT(token, StrEq("int x"));

  memset(token, '\0', MAXTOKENLEN);
  strlcpy(token, "int x = 2;", MAXTOKENLEN);
  EXPECT_THAT(truncate_input(&token, &parser), IsTrue());
  EXPECT_THAT(strlen(token), Eq(5));
  EXPECT_THAT(token, StrEq("int x"));

  memset(token, '\0', MAXTOKENLEN);
  strlcpy(token, "const int x;", MAXTOKENLEN);
  EXPECT_THAT(truncate_input(&token, &parser), IsTrue());
  EXPECT_THAT(strlen(token), Eq(11));
  EXPECT_THAT(token, StrEq("const int x"));

  memset(token, '\0', MAXTOKENLEN);
  strlcpy(token, "int x", MAXTOKENLEN);
  EXPECT_THAT(truncate_input(&token, &parser), IsFalse());
  EXPECT_THAT(StderrMatches("Improperly terminated declaration."), IsTrue());

  memset(token, '\0', MAXTOKENLEN);
  strlcpy(token, ";int x", MAXTOKENLEN);
  EXPECT_THAT(truncate_input(&token, &parser), IsFalse());
  EXPECT_THAT(StderrMatches("Zero-length input string."), IsTrue());

  memset(token, '\0', MAXTOKENLEN);
  strlcpy(token, "   = ", MAXTOKENLEN);
  EXPECT_THAT(truncate_input(&token, &parser), IsFalse());
  EXPECT_THAT(StderrMatches("Zero-length input string."), IsTrue());

  memset(token, '\0', MAXTOKENLEN);
  strlcpy(token, "uint32_t f[21];", MAXTOKENLEN);
  EXPECT_THAT(truncate_input(&token, &parser), IsTrue());
  EXPECT_THAT(strlen(token), Eq(strlen("uint32_t f[21]")));
  EXPECT_THAT(token, StrEq("uint32_t f[21]"));

  memset(token, '\0', MAXTOKENLEN);
  strlcpy(token, "uint32_t f[2] = {3,4};", MAXTOKENLEN);
  EXPECT_THAT(truncate_input(&token, &parser), IsTrue());
  EXPECT_THAT(strlen(token), Eq(strlen("uint32_t f[2]")));
  EXPECT_THAT(token, StrEq("uint32_t f[2]"));

  free(token);
}

TEST_F(ParserSuite, LoadStackSimpleExcessidentifier) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double hash payload";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(0));
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackSimpleExcessType) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double int hash";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(0));
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ProcessFunctionParamsOneParam) {
  char user_input[MAXTOKENLEN];
  const char *query = "double sqrt(double val)";
  // The following characters were processed by the first parser.
  parser.cursor = strlen("double sqrt");

  parser.has_function_params = true;
  parser.start_delim = '(';
  parser.end_delim = ')';
  parser.separator = ',';
  strlcpy(user_input, query, strlen(query) + 1);

  process_secondary_params(&parser, user_input);

  // When process_secondary_params() runs, the first parser has already handled
  // all the text before the opening parentheses.
  EXPECT_THAT(parser.stacklen, Eq(0));
  EXPECT_THAT(parser.cursor, Eq(strlen(query)));
  // The whole string has been consumed.
  EXPECT_THAT(user_input + parser.cursor, StrEq(""));
  ASSERT_THAT(parser.next, Not(IsNull()));
  EXPECT_THAT(parser.next->stacklen, Eq(2));
  EXPECT_THAT(parser.next->stack[0].kind, Eq(type));
  EXPECT_THAT(parser.next->stack[0].string, StrEq("double"));
  EXPECT_THAT(parser.next->stack[1].kind, Eq(identifier));
  EXPECT_THAT(parser.next->stack[1].string, StrEq("val"));
  // Normally freed by pop_stack().
  free(parser.next);
}

TEST_F(ParserSuite, ProcessFunctionParamsOneParamBadDelim) {
  char user_input[MAXTOKENLEN];
  const char *query = "double sqrt(double val";
  // The following characters were processed by the first parser.
  parser.cursor = strlen("double sqrt");
  parser.has_function_params = true;
  parser.start_delim = '(';
  parser.end_delim = ')';
  parser.separator = ',';
  strlcpy(user_input, query, strlen(query) + 1);
  ASSERT_THAT(process_secondary_params(&parser, user_input), IsFalse());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackFunctionExcessidentifier) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double hash(int payload foo)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(0));
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackFunctionExcessType) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double hash(int enum foo)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  parser.err_stream = stderr;
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  EXPECT_THAT(consumed, Eq(0));
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ProcessFunctionParamsTwoParams) {
  char user_input[MAXTOKENLEN];
  const char *query = "uint64_t hash(char *key, uint64_t seed)";
  // The following characters were processed by the first parser.
  parser.cursor = strlen("uint64_t hash");
  struct identifier_props ident;
  initialize_identifier(&ident);
  ident.array_dimensions[0] = 1;
  parser.ident = ident;
  parser.have_type = true;
  parser.has_function_params = true;
  parser.start_delim = '(';
  parser.end_delim = ')';
  parser.separator = ',';
  strlcpy(user_input, query, strlen(query) + 1);

  process_secondary_params(&parser, user_input);
  ASSERT_THAT(parser.next, Not(IsNull()));

  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string char"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string key"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string uint64_t"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string seed"),
      IsTrue());
  struct parser_props *pnext = parser.next;
  while (pnext) {
    struct parser_props *save = pnext->next;
    std::cout << "Test: freeing pnext: " << std::hex << pnext << std::endl;
    free(pnext);
    pnext = save;
  }
}

TEST_F(ParserSuite, LoadStackFunctionParamNoSpace) {
  char user_input[MAXTOKENLEN];
  const char *probe = "extern int put_cmsg(struct msghdr*, int level)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct msghdr"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string level"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind qualifier and string extern"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string put_cmsg"),
      IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ProcessFunctionParamsStrayComma) {
  char user_input[MAXTOKENLEN];
  const char *query = "double sqrt(double val,)";
  // The following characters were processed by the first parser.
  parser.cursor = strlen("double sqrt");

  parser.has_function_params = true;
  parser.start_delim = '(';
  parser.end_delim = ')';
  parser.separator = ',';
  strlcpy(user_input, query, strlen(query) + 1);

  EXPECT_THAT(process_secondary_params(&parser, user_input), IsTrue());
  ASSERT_THAT(parser.next, Not(IsNull()));
  release_parser_resources(&parser);
}

// Parsing succeeds as a side effect of the code added to
// process_secondary_params() in order to deal with function pointers as struct
// members.
TEST_F(ParserSuite, ProcessFunctionParamsStrayMiddleComma) {
  char user_input[MAXTOKENLEN];
  const char *query = "uint64_t hash(char *key, , uint64_t seed)";
  // The following characters were processed by the first parser.
  parser.cursor = strlen("uint64_t hash");

  parser.has_function_params = true;
  parser.start_delim = '(';
  parser.end_delim = ')';
  parser.separator = ',';
  strlcpy(user_input, query, strlen(query) + 1);

  EXPECT_THAT(process_secondary_params(&parser, user_input), IsTrue());
  ASSERT_THAT(parser.next, Not(IsNull()));
  EXPECT_THAT(parser.next->next, Not(IsNull()));
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ProcessFunctionParamsLeadingWhitespace) {
  char user_input[MAXTOKENLEN];
  const char *query = "uint64_t hash(   char *key, uint64_t seed)";
  // The following characters were processed by the first parser.
  parser.cursor = strlen("uint64_t hash");

  parser.has_function_params = true;
  parser.start_delim = '(';
  parser.end_delim = ')';
  parser.separator = ',';
  strlcpy(user_input, query, strlen(query) + 1);

  process_secondary_params(&parser, user_input);
  ASSERT_THAT(parser.next, Not(IsNull()));

  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string char"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string key"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string uint64_t"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string seed"),
      IsTrue());
  struct parser_props *pnext = parser.next;
  while (pnext) {
    struct parser_props *save = pnext->next;
    std::cout << "Test: freeing pnext: " << std::hex << pnext << std::endl;
    free(pnext);
    pnext = save;
  }
}

TEST_F(ParserSuite, ProcessStructMembersOneMemberWithInstanceName) {
  char user_input[MAXTOKENLEN];
  const char *query = "struct node nodelist {int payload;}";
  // The following characters were processed by the first parser.
  parser.cursor = strlen("struct node nodelist");

  parser.is_struct_or_union = true;
  parser.has_struct_or_union_members = true;
  parser.start_delim = '{';
  parser.end_delim = '}';
  parser.separator = ';';
  strlcpy(user_input, query, strlen(query) + 1);

  process_secondary_params(&parser, user_input);

  // When process_secondary_params() runs, the first parser has already handled
  // all the text before the opening parentheses.
  EXPECT_THAT(parser.stacklen, Eq(0));
  EXPECT_THAT(parser.cursor, Eq(strlen("struct node nodelist {int payload};")));
  EXPECT_THAT(user_input + parser.cursor, StrEq(""));
  EXPECT_THAT(parser.is_function, IsFalse());
  EXPECT_THAT(parser.is_enum, IsFalse());
  ASSERT_THAT(parser.next, Not(IsNull()));
  // The subsidiary parser doesn't see "struct".
  EXPECT_THAT(parser.next->is_struct_or_union, IsFalse());
  EXPECT_THAT(parser.next->is_function, IsFalse());
  EXPECT_THAT(parser.next->is_enum, IsFalse());
  EXPECT_THAT(parser.next->stacklen, Eq(2));
  EXPECT_THAT(parser.next->stack[0].kind, Eq(type));
  EXPECT_THAT(parser.next->stack[0].string, StrEq("int"));
  EXPECT_THAT(parser.next->stack[1].kind, Eq(identifier));
  EXPECT_THAT(parser.next->stack[1].string, StrEq("payload"));
  EXPECT_THAT(parser.next->next, IsNull());
  // Normally freed by pop_stack().
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, FunctionReturnsStruct) {
  char inputstr[] = "static struct snd_dlsym_link __SND_DLSYM_VERSION(long "
                    "snd_dlsym_, char *name, char *version); ";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.is_struct_or_union, IsFalse());
  EXPECT_THAT(
      StdoutMatches(
          "__SND_DLSYM_VERSION is a(n) function which returns struct "
          "snd_dlsym_link and takes param(s) snd_dlsym_ is a(n) long int and "
          "name "
          "is a(n) pointer to char and version is a(n) pointer to char and "
          "which has static storage duration and internal linkage"),
      IsTrue());
}

TEST_F(ParserSuite, FunctionReturnsEnum) {
  char inputstr[] = "enum fd_version fd_device_version(struct fd_device *dev);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.is_enum, IsFalse());
  EXPECT_THAT(
      StdoutMatches(
          "fd_device_version is a(n) function which returns enum fd_version "
          "and takes param(s) dev is a(n) pointer to struct fd_device"),
      IsTrue());
}

TEST_F(ParserSuite, PopEmpty) {
  EXPECT_THAT(pop_stack(&parser, true, false), IsFalse());
  EXPECT_THAT(StderrMatches("Attempt to pop empty stack."), IsTrue());
}

TEST_F(ParserSuite, PopOne) {
  struct token token0{type, "int"};
  push_stack(&parser, &token0);
  EXPECT_THAT(pop_stack(&parser, false, false), IsTrue());
  EXPECT_THAT(StdoutMatches("int"), IsTrue());
}

TEST_F(ParserSuite, PopAll) {
  struct token token0{type, "char"};
  push_stack(&parser, &token0);
  struct token token1{qualifier, "*"};
  push_stack(&parser, &token1);
  struct token token2{identifier, "buffer"};
  push_stack(&parser, &token2);

  EXPECT_THAT(pop_all(&parser), IsTrue());
  EXPECT_THAT(StdoutMatches("buffer"), IsTrue());
  EXPECT_THAT(StdoutMatches("is a(n) pointer to"), IsTrue());
  EXPECT_THAT(StdoutMatches("char"), IsTrue());
}

TEST_F(ParserSuite, PopAllOneFunctionParam) {
  struct token token0{type, "double"};
  push_stack(&parser, &token0);
  struct token token1{identifier, "sqrt"};
  push_stack(&parser, &token1);
  parser.has_function_params = true;

  struct parser_props *params_parser = make_parser(&parser);
  ASSERT_THAT(parser.next, Not(IsNull()));
  ASSERT_THAT(parser.next->prev, Not(IsNull()));
  ASSERT_THAT(params_parser->prev, Not(IsNull()));

  struct token token2{type, "int64_t"};
  push_stack(parser.next, &token2);
  struct token token3{identifier, "val"};
  push_stack(parser.next, &token3);

  EXPECT_THAT(pop_all(&parser), IsTrue());
  EXPECT_THAT(StdoutMatches("sqrt"), IsTrue());
  EXPECT_THAT(StdoutMatches("double"), IsTrue());
  EXPECT_THAT(StdoutMatches("val"), IsTrue());
  EXPECT_THAT(StdoutMatches("int64_t"), IsTrue());
}

TEST_F(ParserSuite, PopAllFunctionPtrReturnsPtr) {
  // All these properties pertain to the top-level parser, since the function
  // arguments themselves may well be simple declarations.
  parser.is_function_ptr = true;
  parser.is_function = true;
  parser.has_function_params = true;
  struct token token3{type, "struct mtd_info"};
  push_stack(&parser, &token3);
  struct token token4{qualifier, "*"};
  push_stack(&parser, &token4);
  // Yes, twice.
  push_stack(&parser, &token4);
  struct token token5{identifier, "panic_setup_cb"};
  push_stack(&parser, &token5);

  struct parser_props *params_parser = make_parser(&parser);
  ASSERT_THAT(parser.next, Not(IsNull()));
  ASSERT_THAT(parser.next->prev, Not(IsNull()));
  ASSERT_THAT(params_parser->prev, Not(IsNull()));

  struct token token0{type, "struct mtd_config"};
  push_stack(parser.next, &token0);
  struct token token1{qualifier, "*"};
  push_stack(parser.next, &token1);
  struct token token2{identifier, "mtd"};
  push_stack(parser.next, &token2);

  EXPECT_THAT(pop_all(&parser), IsTrue());

  EXPECT_THAT(StdoutMatches("panic_setup_cb"), IsTrue());
  EXPECT_THAT(StdoutMatches("struct mtd_config"), IsTrue());
  EXPECT_THAT(StdoutMatches("mtd"), IsTrue());
  EXPECT_THAT(StdoutMatches("struct mtd_info"), IsTrue());
  EXPECT_THAT(
      StdoutMatches("pointer to a function which returns pointer to struct"),
      IsTrue());
}

TEST_F(ParserSuite, PopAllTwoFunctionParams) {
  struct token token0{type, "double"};
  push_stack(&parser, &token0);
  struct token token1{identifier, "hash"};
  push_stack(&parser, &token1);
  parser.has_function_params = true;

  struct parser_props *params_parser = make_parser(&parser);
  ASSERT_THAT(parser.next, Not(IsNull()));
  ASSERT_THAT(parser.next->prev, Not(IsNull()));
  ASSERT_THAT(params_parser->prev, Not(IsNull()));

  struct token token2{type, "char"};
  push_stack(parser.next, &token2);
  struct token token3{qualifier, "*"};
  push_stack(parser.next, &token3);
  struct token token4{identifier, "key"};
  push_stack(parser.next, &token4);

  struct parser_props *params_parser2 = make_parser(parser.next);
  ASSERT_THAT(parser.next->next, Not(IsNull()));
  ASSERT_THAT(parser.next->next->prev, Not(IsNull()));
  ASSERT_THAT(params_parser2->prev, Not(IsNull()));

  struct token token5{type, "int64_t"};
  push_stack(parser.next->next, &token5);
  struct token token6{identifier, "seed"};
  push_stack(parser.next->next, &token6);

  EXPECT_THAT(pop_all(&parser), IsTrue());
  EXPECT_THAT(StdoutMatches("hash"), IsTrue());
  EXPECT_THAT(StdoutMatches("double"), IsTrue());
  EXPECT_THAT(StdoutMatches("key"), IsTrue());
  EXPECT_THAT(StdoutMatches("pointer"), IsTrue());
  EXPECT_THAT(StdoutMatches("char"), IsTrue());
  EXPECT_THAT(StdoutMatches("seed"), IsTrue());
  EXPECT_THAT(StdoutMatches("int64_t"), IsTrue());
}

/* "float msg[3][4];" */
TEST_F(ParserSuite, PopSpecifiedArrayLengths) {
  parser.num_identifiers = 1;
  parser.ident.array_dimensions[0] = 2;
  parser.ident.array_lengths[0] = 2;
  parser.ident.last_dimension[0] = SPECIFIED;
  struct token token0{type, "float"};
  push_stack(&parser, &token0);
  struct token token1{length, "4"};
  push_stack(&parser, &token1);
  struct token token2{length, "3"};
  push_stack(&parser, &token2);
  struct token token3{identifier, "msg"};
  push_stack(&parser, &token3);
  ASSERT_THAT(parser.stacklen, Eq(4));

  ASSERT_THAT(pop_all(&parser), IsTrue());
  EXPECT_THAT(StdoutMatches("msg"), IsTrue());
  EXPECT_THAT(StdoutMatches("array of"), IsTrue());
  EXPECT_THAT(StdoutMatches("3x4"), IsTrue());
  EXPECT_THAT(StdoutMatches("float"), IsTrue());
}

/* "float msg[];" */
TEST_F(ParserSuite, PopUnspecifiedArrayLength) {
  parser.num_identifiers = 1;
  parser.ident.array_dimensions[0] = 1;
  parser.ident.array_lengths[0] = 0;
  parser.ident.last_dimension[0] = UNSPECIFIED;
  struct token token0{type, "float"};
  push_stack(&parser, &token0);
  struct token token1{identifier, "msg"};
  push_stack(&parser, &token1);
  ASSERT_THAT(parser.stacklen, Eq(2));

  ASSERT_THAT(pop_all(&parser), IsTrue());
  EXPECT_THAT(StdoutMatches("msg"), IsTrue());
  EXPECT_THAT(StdoutMatches("array of"), IsTrue());
  EXPECT_THAT(StdoutMatches("float"), IsTrue());
  EXPECT_THAT(StdoutMatches("x"), IsFalse());
}

/* "float msg[4][];" */
TEST_F(ParserSuite, PopPartiallyUnspecifiedArrayLengths) {
  parser.num_identifiers = 1;
  parser.ident.array_dimensions[0] = 2;
  parser.ident.array_lengths[0] = 1;
  parser.ident.last_dimension[0] = UNSPECIFIED;
  struct token token0{type, "float"};
  push_stack(&parser, &token0);
  struct token token1{length, "4"};
  push_stack(&parser, &token1);
  struct token token2{identifier, "msg"};
  push_stack(&parser, &token2);
  ASSERT_THAT(parser.stacklen, Eq(3));

  ASSERT_THAT(pop_all(&parser), IsTrue());
  EXPECT_THAT(StdoutMatches("msg"), IsTrue());
  EXPECT_THAT(StdoutMatches("array of"), IsTrue());
  EXPECT_THAT(StdoutMatches("4x?"), IsTrue());
  EXPECT_THAT(StdoutMatches("float"), IsTrue());
}

/* "float msg[4][], y;" */
TEST_F(ParserSuite, PopDeclaratorListPartiallyUnspecifiedArrayLengthsFirst) {
  parser.is_declarator_list = true;
  parser.num_identifiers = 2;
  parser.ident.array_dimensions[0] = 2;
  parser.ident.array_lengths[0] = 1;
  parser.ident.last_dimension[0] = UNSPECIFIED;
  struct token token0{type, "float"};
  push_stack(&parser, &token0);
  struct token token1{length, "4"};
  push_stack(&parser, &token1);
  struct token token2{identifier, "msg"};
  push_stack(&parser, &token2);
  struct token token3{identifier, "y"};
  push_stack(&parser, &token3);
  ASSERT_THAT(parser.stacklen, Eq(4));

  ASSERT_THAT(pop_all(&parser), IsTrue());
  EXPECT_THAT(StdoutMatches("y is a(n)"), IsTrue());
  EXPECT_THAT(StdoutMatches("and"), IsTrue());
  EXPECT_THAT(StdoutMatches("msg is a(n)"), IsTrue());
  EXPECT_THAT(StdoutMatches("array of"), IsTrue());
  EXPECT_THAT(StdoutMatches("4x?"), IsTrue());
  EXPECT_THAT(StdoutMatches("float"), IsTrue());
}

/* "float y, msg[4][];" */
TEST_F(ParserSuite, PopDeclaratorListPartiallyUnspecifiedArrayLengthsLast) {
  parser.is_declarator_list = true;
  parser.num_identifiers = 2;
  parser.ident.array_dimensions[1] = 2;
  parser.ident.array_lengths[1] = 1;
  parser.ident.last_dimension[1] = UNSPECIFIED;
  struct token token0{type, "float"};
  push_stack(&parser, &token0);
  struct token token1{identifier, "y"};
  push_stack(&parser, &token1);
  struct token token2{length, "4"};
  push_stack(&parser, &token2);
  struct token token3{identifier, "msg"};
  push_stack(&parser, &token3);
  ASSERT_THAT(parser.stacklen, Eq(4));

  ASSERT_THAT(pop_all(&parser), IsTrue());
  EXPECT_THAT(StdoutMatches("msg is a(n)"), IsTrue());
  EXPECT_THAT(StdoutMatches("array of"), IsTrue());
  EXPECT_THAT(StdoutMatches("4x?"), IsTrue());
  EXPECT_THAT(StdoutMatches("and"), IsTrue());
  EXPECT_THAT(StdoutMatches("y is a(n)"), IsTrue());
  EXPECT_THAT(StdoutMatches("float"), IsTrue());
}

TEST_F(ParserSuite, Showstack) {
  struct token token0{type, "int"};
  push_stack(&parser, &token0);
  struct token token1{qualifier, "const"};
  push_stack(&parser, &token1);
  showstack(&parser.stack[0], parser.stacklen, parser.out_stream, __LINE__);
  EXPECT_THAT(StdoutMatches("Stack at"), IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind qualifier and string const"),
      IsTrue());
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
}

TEST_F(ParserSuite, ShowParsersFromHead) {
  // Create and check the parser list.
  _cleanup_(freep) struct parser_props *parser1 = make_parser(&parser);
  ASSERT_THAT(parser1, Not(IsNull()));
  _cleanup_(freep) struct parser_props *parser2 = make_parser(parser1);
  ASSERT_THAT(parser2, Not(IsNull()));
  EXPECT_THAT(parser1->prev, Eq(&parser));
  EXPECT_THAT(parser.next->next, Eq(parser2));
  EXPECT_THAT(parser1->next, Eq(parser2));
  EXPECT_THAT(parser2->prev, Eq(parser1));
  EXPECT_THAT(parser2->prev->prev, Eq(&parser));

  show_parser_list(&parser, __LINE__);

  const std::string descender{"-->"};
  const std::string head{"HEAD at"};
  std::ostringstream oss0{};
  oss0 << &parser;
  std::ostringstream oss1{};
  oss1 << parser1;
  std::ostringstream oss2{};
  oss2 << parser2;
  EXPECT_THAT(StderrMatches(head) && StderrMatches(oss0.str() + descender),
              IsTrue());
  EXPECT_THAT(StderrMatches(descender + oss1.str()), IsTrue());
  EXPECT_THAT(StderrMatches(descender + oss2.str()), IsTrue());
}

TEST_F(ParserSuite, ShowParsersFromTail) {
  // Create and check the parser list.
  _cleanup_(freep) struct parser_props *parser1 = make_parser(&parser);
  ASSERT_THAT(parser1, Not(IsNull()));
  _cleanup_(freep) struct parser_props *parser2 = make_parser(parser1);
  ASSERT_THAT(parser2, Not(IsNull()));
  EXPECT_THAT(parser1->prev, Eq(&parser));
  EXPECT_THAT(parser.next->next, Eq(parser2));
  EXPECT_THAT(parser1->next, Eq(parser2));
  EXPECT_THAT(parser2->prev, Eq(parser1));
  EXPECT_THAT(parser2->prev->prev, Eq(&parser));

  show_parser_list(parser2, __LINE__);
  const std::string descender{"-->"};
  const std::string head{"HEAD at"};
  std::ostringstream oss0{};
  oss0 << &parser;
  std::ostringstream oss1{};
  oss1 << parser1;
  std::ostringstream oss2{};
  oss2 << parser2;
  EXPECT_THAT(StderrMatches(head) && StderrMatches(oss0.str() + descender),
              IsTrue());
  EXPECT_THAT(StderrMatches(descender + oss1.str()), IsTrue());
  EXPECT_THAT(StderrMatches(descender + oss2.str()), IsTrue());
}

TEST_F(ParserSuite, ShowParsersReverse) {
  // Create and check the parser list.
  _cleanup_(freep) struct parser_props *parser1 = make_parser(&parser);
  _cleanup_(freep) struct parser_props *parser2 = make_parser(parser1);

  show_parser_reverse_list(parser2);

  const std::string descender{"<--"};
  const std::string tail{"TAIL: "};
  std::ostringstream oss0{};
  oss0 << &parser;
  std::ostringstream oss1{};
  oss1 << parser1;
  std::ostringstream oss2{};
  oss2 << parser2;
  EXPECT_THAT(StderrMatches(tail) && StderrMatches(oss2.str() + descender),
              IsTrue());
  EXPECT_THAT(StderrMatches(descender + oss1.str()), IsTrue());
  EXPECT_THAT(StderrMatches(descender + oss0.str()), IsTrue());
}

TEST_F(ParserSuite, GetHeadParser) {
  struct parser_props *parser0 = make_parser(&parser);
  struct parser_props *parser1 = make_parser(parser0);
  struct parser_props *parser2 = make_parser(parser1);
  struct parser_props *head = get_head_parser(parser2);
  std::ostringstream oss0{};
  oss0 << head;
  std::ostringstream oss1{};
  oss1 << &parser;
  EXPECT_THAT(oss0.str(), StrEq(oss1.str()));
  release_parser_resources(head);
}

TEST_F(ParserSuite, GetTailParser) {
  struct parser_props *parser0 = make_parser(&parser);
  struct parser_props *parser1 = make_parser(parser0);
  struct parser_props *parser2 = make_parser(parser1);
  struct parser_props *tail = get_tail_parser(&parser);
  std::ostringstream oss0{};
  oss0 << tail;
  std::ostringstream oss1{};
  oss1 << parser2;
  EXPECT_THAT(oss0.str(), StrEq(oss1.str()));
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackWorks) {
  char user_input[MAXTOKENLEN];
  const char *probe = "const int* x";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind qualifier and string const"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 2 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 3 has kind identifier and string x"),
              IsTrue());
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
}

TEST_F(ParserSuite, SimpleFunction) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double sqrt()";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen("double sqrt")));
  // When there are no function parameters, there is no second parser.
  EXPECT_THAT(parser.next, IsNull());
  EXPECT_THAT(parser.stack[1].kind, Eq(identifier));
  EXPECT_THAT(parser.stack[1].string, StrEq("sqrt"));
}

TEST_F(ParserSuite, SimpleFunctionBadParams) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double sqrt(double .)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  ASSERT_THAT(consumed, Eq(0));
  EXPECT_THAT(StderrMatches("Failed to load last function parameter double ."),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, SimpleFunctionBadParams1) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double sqrt(double .a)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  ASSERT_THAT(consumed, Eq(0));
  EXPECT_THAT(StderrMatches("Failed to load last function parameter double .a"),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, SimpleFunctionBadParams2) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double sqrt(double a .)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  ASSERT_THAT(consumed, Eq(0));
  EXPECT_THAT(StderrMatches("Expression ends with erroneous output: .)"),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, SimpleFunctionBadParams3) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double sqrt(double .)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  ASSERT_THAT(consumed, Eq(0));
  EXPECT_THAT(StderrMatches("Failed to load last function parameter double ."),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, SimpleFunctionBadParams4) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double sqrt(.)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  ASSERT_THAT(consumed, Eq(0));
  EXPECT_THAT(StderrMatches("Expression ends with erroneous output:  sqrt(.)"),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, SimpleFunctionBadParams5) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double sqrt(int .a)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  ASSERT_THAT(consumed, Eq(0));
  EXPECT_THAT(StderrMatches("Failed to load last function param"), IsTrue());
  EXPECT_THAT(StderrMatches("int .a"), IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, SimpleFunctionBadParams6) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double sqrt(int a.)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  ASSERT_THAT(consumed, Eq(0));
  EXPECT_THAT(StderrMatches("Failed to load last function param"), IsTrue());
  EXPECT_THAT(StderrMatches("int a."), IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, SimpleFunctionBadParams7) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double sqrt(int a,?)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  ASSERT_THAT(consumed, Eq(0));
  EXPECT_THAT(StderrMatches("Expression ends with erroneous output: ?)"),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, SimpleFunctionBadParams8) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double sqrt(int a?)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  ASSERT_THAT(consumed, Eq(0));
  EXPECT_THAT(StderrMatches("Junk trailing declaration: ?"), IsTrue());
  EXPECT_THAT(StderrMatches("Failed to load last function parameter int a?"),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, SimpleFunctionBadParams9) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double sqrt(int a,const)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  ASSERT_THAT(consumed, Eq(0));
  EXPECT_THAT(StderrMatches("Failed to load last function param"), IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, SimpleFunctionBadDelims) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double sqrt(";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(0));
  EXPECT_THAT(StderrMatches("Unmatched parentheses:  sqrt("), IsTrue());
}

TEST_F(ParserSuite, LoadStackParensTerminatorOneFunctionParam) {
  char user_input[MAXTOKENLEN];
  const char *probe = "uint64_t hash(char *str)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  EXPECT_THAT(load_stack(&parser, user_input),
              Eq(strlen("uint64_t hash(char *str)")));
  EXPECT_THAT(parser.is_function, IsTrue());
  EXPECT_THAT(parser.has_function_params, IsTrue());
  ASSERT_THAT(parser.next, Not(IsNull()));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string char"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string str"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string uint64_t"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string hash"),
      IsTrue());
  // Otherwise freed by pop_all().
  free(parser.next);
}

TEST_F(ParserSuite, LoadStackCommaTerminatorFunction) {
  char user_input[MAXTOKENLEN];
  const char *probe = "uint64_t hash(char *str, uint64_t seed)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  EXPECT_THAT(load_stack(&parser, user_input), Eq(strlen(probe)));
  show_parser_list(&parser, __LINE__);
  ASSERT_THAT(parser.next, Not(IsNull()));
  EXPECT_THAT(parser.next->next, Not(IsNull()));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string uint64_t"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string seed"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string char"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string str"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string uint64_t"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string hash"),
      IsTrue());
  // Otherwise freed by pop_all().
  free(parser.next->next);
  free(parser.next);
}

TEST_F(ParserSuite, LoadStackExtraComma) {
  char user_input[MAXTOKENLEN];
  const char *probe =
      "uint64_t hash( char *str,  uint64_t seed, size_t len,, )";
  strlcpy(user_input, probe, strlen(probe) + 1);

  // tokenize_secondary_params() in process_secondary_params() overwrites the
  // first comma with NULL, dropping the rest of the string.
  EXPECT_THAT(load_stack(&parser, user_input), Eq(0));
  EXPECT_THAT(StderrMatches("Expression ends with erroneous output: , )"),
              IsTrue());
  // Otherwise freed by pop_all().
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackArrayNoLength) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double val[]";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(parser.stacklen, Eq(2));
  //  First '[' is consumed; "]" is not. */
  EXPECT_THAT(consumed, Eq(strlen(probe) - 1));
  EXPECT_THAT(parser.ident.array_dimensions[0], Eq(1));
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(0));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string double"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string val"),
      IsTrue());
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
}

TEST_F(ParserSuite, LoadStackArrayLength) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double val[111]";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  // In load_stack(), "]" is consumed but not copied into output. */
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(parser.stacklen, Eq(3));
  EXPECT_THAT(parser.ident.array_dimensions[0], Eq(1));
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(1));
  EXPECT_THAT(parser.ident.last_dimension[0], Eq(SPECIFIED));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string double"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind length and string 111"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string val"),
      IsTrue());
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
}

TEST_F(ParserSuite, LoadStackTwoDimArrayOneLength) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double val[1][]";
  strlcpy(user_input, probe, strlen(probe) + 1);
  EXPECT_THAT(load_stack(&parser, user_input), Eq(strlen(probe)));
  EXPECT_THAT(parser.stacklen, Eq(3));
  EXPECT_THAT(parser.ident.array_dimensions[0], Eq(2));
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(1));
  EXPECT_THAT(parser.ident.last_dimension[0], Eq(UNSPECIFIED));
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
}

TEST_F(ParserSuite, LoadStackTwoDimArrayTwoLengths) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double val[8][4]";
  strlcpy(user_input, probe, strlen(probe) + 1);
  EXPECT_THAT(load_stack(&parser, user_input), Eq(strlen(probe)));
  EXPECT_THAT(parser.stacklen, Eq(4));
  EXPECT_THAT(parser.ident.array_dimensions[0], Eq(2));
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(2));
  EXPECT_THAT(parser.ident.last_dimension[0], Eq(SPECIFIED));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string double"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind length and string 4"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 2 has kind length and string 8"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 3 has kind identifier and string val"),
      IsTrue());
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
}

TEST_F(ParserSuite, LoadStackThreeDimArrayTwoLengths) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double val[8][4][]";
  strlcpy(user_input, probe, strlen(probe) + 1);
  EXPECT_THAT(load_stack(&parser, user_input), Eq(strlen(probe)));
  EXPECT_THAT(parser.stacklen, Eq(4));
  EXPECT_THAT(parser.ident.array_dimensions[0], Eq(3));
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(2));
  EXPECT_THAT(parser.ident.last_dimension[0], Eq(UNSPECIFIED));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string double"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind length and string 4"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 2 has kind length and string 8"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 3 has kind identifier and string val"),
      IsTrue());
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
}

TEST_F(ParserSuite, LoadStackThreeDimArrayThreeLengths) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double val[8][4][11]";
  strlcpy(user_input, probe, strlen(probe) + 1);
  EXPECT_THAT(load_stack(&parser, user_input), Eq(strlen(probe)));
  EXPECT_THAT(parser.stacklen, Eq(5));
  EXPECT_THAT(parser.ident.array_dimensions[0], Eq(3));
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(3));
  EXPECT_THAT(parser.ident.last_dimension[0], Eq(SPECIFIED));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string double"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind length and string 11"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 2 has kind length and string 4"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 3 has kind length and string 8"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 4 has kind identifier and string val"),
      IsTrue());
}

TEST_F(ParserSuite, LoadStackBadArray) {
  char user_input[MAXTOKENLEN];
  const char *probe = "double val[42";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(0));
}

TEST_F(ParserSuite, LegalEnumForwardDeclaration) {
  char user_input[MAXTOKENLEN];
  const char *probe = "enum State state";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(parser.is_enum, IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string enum State"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string state"),
      IsTrue());
}

TEST_F(ParserSuite, TypedefEnumForwardDeclaration) {
  char user_input[MAXTOKENLEN];
  const char *probe = "typedef enum State state";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(parser.is_enum, IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string enum State"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string state"),
      IsTrue());
}

TEST_F(ParserSuite, IllegalEnumForwardDeclaration) {
  char user_input[MAXTOKENLEN];
  const char *probe = "enum State";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  /*
   * The parser has not yet searched for enumeration constants.  Thus, at the
   * point that handled_compound_type returns, there is no error, and
   * consequently no error message.   The error is detected only by
   * input_parsing_successful(). */
  EXPECT_THAT(consumed, Eq(0));
}

TEST_F(ParserSuite, LoadStackOneEnumeratorNoIdentifier) {
  char user_input[MAXTOKENLEN];
  const char *probe = "enum State {GAS}";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(parser.is_enum, IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(1));
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string enum State"),
      IsTrue());
  EXPECT_THAT(parser.enumerator_list, StrEq("GAS"));
}

TEST_F(ParserSuite, LoadStackOneEnumeratorWithIdentifier) {
  char user_input[MAXTOKENLEN];
  const char *probe = "enum State state {GAS}";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(parser.is_enum, IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(2));
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string enum State"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string state"),
      IsTrue());
  EXPECT_THAT(parser.enumerator_list, StrEq("GAS"));
}

TEST_F(ParserSuite, LoadStackOneEnumeratorWithTrailingIdentifier) {
  char user_input[MAXTOKENLEN];
  const char *probe = "enum State {GAS} state";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(parser.is_enum, IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(2));
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string enum State"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string state"),
      IsTrue());
  EXPECT_THAT(parser.enumerator_list, StrEq("GAS"));
}

TEST_F(ParserSuite, LoadStackSimpleStruct) {
  char user_input[MAXTOKENLEN];
  const char *probe = "struct node nodelist { int payload; struct node *next;}";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(parser.has_struct_or_union_members, IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(2));
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct node"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string nodelist"),
      IsTrue());

  ASSERT_THAT(parser.next, Not(IsNull()));
  EXPECT_THAT(parser.next->stacklen, Eq(2));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string payload"),
      IsTrue());

  ASSERT_THAT(parser.next->next, Not(IsNull()));
  EXPECT_THAT(parser.next->next->stacklen, Eq(3));
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct node"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string next"),
      IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackStructTrailingInstanceName) {
  char user_input[MAXTOKENLEN];
  const char *probe = "struct node { int payload; struct node *next;} nodelist";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  // -1 because final ';' is not counted.
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(parser.has_struct_or_union_members, IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(2));
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct node"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string nodelist"),
      IsTrue());

  ASSERT_THAT(parser.next, Not(IsNull()));
  EXPECT_THAT(parser.next->stacklen, Eq(2));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string payload"),
      IsTrue());

  ASSERT_THAT(parser.next->next, Not(IsNull()));
  EXPECT_THAT(parser.next->next->stacklen, Eq(3));
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct node"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string next"),
      IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackStructNoInstanceName) {
  char user_input[MAXTOKENLEN];
  const char *probe = "struct node { int payload; struct node *next;}";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  // -1 because '}' is not counted.
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(parser.has_struct_or_union_members, IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(1));
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct node"),
      IsTrue());

  ASSERT_THAT(parser.next, Not(IsNull()));
  EXPECT_THAT(parser.next->stacklen, Eq(2));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string payload"),
      IsTrue());

  ASSERT_THAT(parser.next->next, Not(IsNull()));
  EXPECT_THAT(parser.next->next->stacklen, Eq(3));
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct node"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string next"),
      IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackStructNoInstanceNameMissingLeadingSpace) {
  char user_input[MAXTOKENLEN];
  const char *probe = "struct node{ int payload; struct node *next;}";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(0));
  EXPECT_THAT(parser.stacklen, Eq(0));
}

TEST_F(ParserSuite, LoadStackStructExcessidentifier) {
  char user_input[MAXTOKENLEN];
  const char *probe = "struct node { int payload foo; struct node *next;}";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(0));
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackStructExcessType) {
  char user_input[MAXTOKENLEN];
  const char *probe = "struct node { int enum payload; struct node *next;}";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  parser.err_stream = stderr;
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  EXPECT_THAT(consumed, Eq(0));
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackEnumInstanceNameMissingLeadingSpace) {
  char user_input[MAXTOKENLEN];
  const char *probe = "enum State state{GAS}";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  EXPECT_THAT(consumed, Eq(0));
}

TEST_F(ParserSuite, LoadStackTypedef) {
  char user_input[MAXTOKENLEN];
  const char *probe = "typedef int mm_id_t";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(parser.is_typedef, IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(2));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string mm_id_t"),
      IsTrue());
}

TEST_F(ParserSuite, LoadStackFunctionPtrOneParamWithIdentifier) {
  char user_input[MAXTOKENLEN];
  const char *probe = "int (*open) (struct inode *blk)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string open"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct inode"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string blk"),
      IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackFunctionPtrOneParamNoIdentifier) {
  char user_input[MAXTOKENLEN];
  const char *probe = "int (*open) (struct inode *)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string open"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct inode"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackFunctionPtrOneParamCompoundTypeNoSpace) {
  char user_input[MAXTOKENLEN];
  const char *probe = "int (*open) (struct inode*)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string open"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct inode"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackFunctionPtrTwoParamsWithIdentifiers) {
  char user_input[MAXTOKENLEN];
  const char *probe = "int (*open) (struct inode *blk, struct file *dir)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string open"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct inode"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string blk"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct file"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string dir"),
      IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackFunctionPtrTwoParamsNoIdentifiers) {
  char user_input[MAXTOKENLEN];
  const char *probe = "int (*open) (struct inode *, struct file *)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string open"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct inode"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct file"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackTwoFunctionPtrsInStructNoFunctionParams) {
  char user_input[MAXTOKENLEN];
  const char *probe =
      "struct file_operations {int (*open)(); ssize_t (*read)(); }";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string open"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string ssize_t"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string read"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches(
          "Token number 0 has kind type and string struct file_operations"),
      IsTrue());
  ASSERT_THAT(parser.next, Not(IsNull()));
  ASSERT_THAT(parser.next->next, Not(IsNull()));
  // Assure that there are no unexpected parsers producing garbage on the
  // output.
  EXPECT_THAT(parser.next->next->next, IsNull());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackTwoFunctionPtrsInStructTrailingFunctionParam) {
  char user_input[MAXTOKENLEN];
  const char *probe =
      "struct f {int (*open)(); ssize_t (*read)(struct inode *); }";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string open"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct inode"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string ssize_t"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string read"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string struct f"),
              IsTrue());
  ASSERT_THAT(parser.next, Not(IsNull()));
  ASSERT_THAT(parser.next->next, Not(IsNull()));
  ASSERT_THAT(parser.next->next->next, Not(IsNull()));
  // Assure that there are no unexpected parsers producing garbage on the
  // output.
  EXPECT_THAT(parser.next->next->next->next, IsNull());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackFunctionPtrReturnsPtr) {
  char user_input[MAXTOKENLEN];
  const char *probe =
      "struct mtd_info *(*panic_setup_cb)(struct mtd_info *mtd)";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct mtd_info"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string mtd"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string struct mtd_info"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 2 has kind qualifier and string *"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches(
          "Token number 3 has kind identifier and string panic_setup_cb"),
      IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackNestedStruct) {
  char user_input[MAXTOKENLEN];
  const char *probe = "struct ethtool_hist { struct ethtool_value { u64 sum; "
                      "u32 per_lane; }; }";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string u64"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string sum"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string u32"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string per_lane"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches(
          "Token number 0 has kind type and string struct ethtool_value"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches(
          "Token number 0 has kind type and string struct ethtool_hist"),
      IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackNestedAnonymousUnion) {
  char user_input[MAXTOKENLEN];
  const char *probe = "struct ethtool_info { union { enum ethtool_autoneg "
                      "autoneg; enum ethtool_training training; }; }";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(
      StdoutMatches(
          "Token number 0 has kind type and string enum ethtool_autoneg"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string autoneg"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches(
          "Token number 0 has kind type and string enum ethtool_training"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string training"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string union"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches(
          "Token number 0 has kind type and string struct ethtool_info"),
      IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackNestedUnionTrailingInstanceName) {
  char user_input[MAXTOKENLEN];
  const char *probe = "struct v { union pad { char  c[5]; float f; } p; }";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  // Trailing delimiters are not included in cursor count in
  // load_next_secondary_param().
  // Trailing separator is overwritten with NULL in tokenize_struct_params().
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string char"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind length and string 5"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 2 has kind identifier and string c"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string float"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind identifier and string f"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 0 has kind type and string union pad"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind identifier and string p"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string struct v"),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, LoadStackReorder) {
  char user_input[MAXTOKENLEN];
  const char *probe = "const int x";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind qualifier and string const"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 2 has kind identifier and string x"),
              IsTrue());
}

TEST_F(ParserSuite, LoadStackReorderArrayLengths) {
  char user_input[MAXTOKENLEN];
  const char *probe = "const int x[8][]";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind qualifier and string const"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 2 has kind length and string 8"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 3 has kind identifier and string x"),
              IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(4));
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
}

TEST_F(ParserSuite, LoadStackDeclaratorListTrailingArray) {
  char user_input[MAXTOKENLEN];
  const char *probe = "int x, y[8]";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind identifier and string x"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 2 has kind length and string 8"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 3 has kind identifier and string y"),
              IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(4));
  EXPECT_THAT(parser.ident.last_dimension[0], Eq(UNKNOWN));
  EXPECT_THAT(parser.ident.array_dimensions[0], Eq(0));
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(0));
  EXPECT_THAT(parser.ident.last_dimension[1], Eq(SPECIFIED));
  EXPECT_THAT(parser.ident.array_dimensions[1], Eq(1));
  EXPECT_THAT(parser.ident.array_lengths[1], Eq(1));
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
}

TEST_F(ParserSuite, LoadStackDeclaratorListLeadingArray) {
  char user_input[MAXTOKENLEN];
  const char *probe = "int x[8], y";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind length and string 8"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 2 has kind identifier and string x"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 3 has kind identifier and string y"),
              IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(4));
  EXPECT_THAT(parser.ident.last_dimension[0], Eq(SPECIFIED));
  EXPECT_THAT(parser.ident.array_dimensions[0], Eq(1));
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(1));
  EXPECT_THAT(parser.ident.last_dimension[1], Eq(UNKNOWN));
  EXPECT_THAT(parser.ident.array_dimensions[1], Eq(0));
  EXPECT_THAT(parser.ident.array_lengths[1], Eq(0));
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
}

TEST_F(ParserSuite, LoadStackDeclaratorListTrailingUnspecifiedDimension) {
  char user_input[MAXTOKENLEN];
  const char *probe = "int x, y[8][]";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind identifier and string x"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 2 has kind length and string 8"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 3 has kind identifier and string y"),
              IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(4));
  EXPECT_THAT(parser.ident.array_dimensions[0], Eq(0));
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(0));
  EXPECT_THAT(parser.ident.array_dimensions[1], Eq(2));
  EXPECT_THAT(parser.ident.array_lengths[1], Eq(1));
  EXPECT_THAT(parser.ident.last_dimension[1], Eq(UNSPECIFIED));
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
}

TEST_F(ParserSuite, LoadStackDeclaratorListLeadingUnspecifiedLength) {
  char user_input[MAXTOKENLEN];
  const char *probe = "int x[8][], y";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind length and string 8"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 2 has kind identifier and string x"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 3 has kind identifier and string y"),
              IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(4));
  EXPECT_THAT(parser.ident.array_dimensions[0], Eq(2));
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(1));
  EXPECT_THAT(parser.ident.last_dimension[0], Eq(UNSPECIFIED));
  EXPECT_THAT(parser.ident.array_dimensions[1], Eq(0));
  EXPECT_THAT(parser.ident.array_lengths[1], Eq(0));
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
}

TEST_F(ParserSuite, LoadStackDeclaratorListTrailingOnlyUnspecifiedDimension) {
  char user_input[MAXTOKENLEN];
  const char *probe = "int x, y[]";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind identifier and string x"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 2 has kind identifier and string y"),
              IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(3));
  EXPECT_THAT(parser.ident.last_dimension[1], Eq(UNSPECIFIED));
  EXPECT_THAT(parser.ident.array_dimensions[1], Eq(1));
  EXPECT_THAT(parser.ident.array_lengths[1], Eq(0));
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
}

TEST_F(ParserSuite, LoadStackDeclaratorListLeadingOnlyUnspecifiedDimension) {
  char user_input[MAXTOKENLEN];
  const char *probe = "int x[], y";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 1 has kind identifier and string x"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("Token number 2 has kind identifier and string y"),
              IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(3));
  EXPECT_THAT(parser.ident.last_dimension[0], Eq(UNSPECIFIED));
  EXPECT_THAT(parser.ident.array_dimensions[0], Eq(1));
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(0));
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
}

TEST_F(ParserSuite, LoadStackSingleBitfield) {
  char user_input[MAXTOKENLEN];
  const char *probe = "bool rx_support:1";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string bool"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string rx_support"),
      IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(2));
  ASSERT_THAT(parser.num_identifiers, Eq(1));
  EXPECT_THAT(parser.ident.is_bitfield[0], IsTrue());
  EXPECT_THAT(parser.ident.bitfield_width[0], Eq(1));
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
}

TEST_F(ParserSuite, LoadStackDeclaratorListBitfieldBoth) {
  char user_input[MAXTOKENLEN];
  const char *probe = "int rx_support:2, tx_support:1";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string int"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string rx_support"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string tx_support"),
      IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(3));
  EXPECT_THAT(parser.is_declarator_list, IsTrue());
  ASSERT_THAT(parser.num_identifiers, Eq(2));
  EXPECT_THAT(parser.ident.is_bitfield[0], IsTrue());
  EXPECT_THAT(parser.ident.is_bitfield[1], IsTrue());
  EXPECT_THAT(parser.ident.bitfield_width[0], Eq(2));
  EXPECT_THAT(parser.ident.bitfield_width[1], Eq(1));
}

TEST_F(ParserSuite, LoadStackDeclaratorListBitfieldFirst) {
  char user_input[MAXTOKENLEN];
  const char *probe = "bool rx_support:1, tx_support";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string bool"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string rx_support"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string tx_support"),
      IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(3));
  EXPECT_THAT(parser.is_declarator_list, IsTrue());
  ASSERT_THAT(parser.num_identifiers, Eq(2));
  EXPECT_THAT(parser.ident.is_bitfield[0], IsTrue());
  EXPECT_THAT(parser.ident.is_bitfield[1], IsFalse());
  EXPECT_THAT(parser.ident.bitfield_width[0], Eq(1));
  EXPECT_THAT(parser.ident.bitfield_width[1], Eq(0));
}

TEST_F(ParserSuite, LoadStackDeclaratorListBitfieldLast) {
  char user_input[MAXTOKENLEN];
  const char *probe = "bool rx_support, tx_support:1";
  strlcpy(user_input, probe, strlen(probe) + 1);
  std::size_t consumed = load_stack(&parser, user_input);
  EXPECT_THAT(consumed, Eq(strlen(probe)));
  showstack(&parser.stack[0], parser.stacklen, stdout, __LINE__);
  EXPECT_THAT(StdoutMatches("Token number 0 has kind type and string bool"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 1 has kind identifier and string rx_support"),
      IsTrue());
  EXPECT_THAT(
      StdoutMatches("Token number 2 has kind identifier and string tx_support"),
      IsTrue());
  EXPECT_THAT(parser.stacklen, Eq(3));
  EXPECT_THAT(parser.is_declarator_list, IsTrue());
  ASSERT_THAT(parser.num_identifiers, Eq(2));
  EXPECT_THAT(parser.ident.is_bitfield[0], IsFalse());
  EXPECT_THAT(parser.ident.is_bitfield[1], IsTrue());
  EXPECT_THAT(parser.ident.bitfield_width[0], Eq(0));
  EXPECT_THAT(parser.ident.bitfield_width[1], Eq(1));
}

TEST_F(ParserSuite, ParseSimpleExpression) {
  char inputstr[] = "int x;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // The output has a trailng space in case there's output after the type.
  EXPECT_THAT(StdoutMatches("x is a(n) int "), IsTrue());
}

TEST_F(ParserSuite, ParsePtrExpression) {
  char inputstr[] = "int *x;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("x is a(n) pointer to int "), IsTrue());
}

TEST_F(ParserSuite, ParsePtrExpressionWithSpace) {
  char inputstr[] = "int * x;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("x is a(n) pointer to int "), IsTrue());
}

TEST_F(ParserSuite, ParsePtrExpressionAlternate) {
  char inputstr[] = "int* x;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("x is a(n) pointer to int "), IsTrue());
}

TEST_F(ParserSuite, ParsePtrPtrExpression) {
  char inputstr[] = "int **x;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("x is a(n) pointer to pointer to int "), IsTrue());
}

TEST_F(ParserSuite, ParsePtrPtrExpressionSpace) {
  char inputstr[] = "int * *x;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("x is a(n) pointer to pointer to int "), IsTrue());
}

TEST_F(ParserSuite, ParseRestrictedPtrExpression) {
  char inputstr[] = "int * restrict x;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.is_pointer, IsTrue());
  // Identifiers have been removed by pop_stack().
  EXPECT_THAT(parser.num_identifiers, Eq(0));
  EXPECT_THAT(StdoutMatches("x is a(n) restrict pointer to int "), IsTrue());
}

TEST_F(ParserSuite, ParseVolatilePtrExpression) {
  char inputstr[] = "int * volatile x;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.is_pointer, IsTrue());
  EXPECT_THAT(StdoutMatches("x is a(n) volatile pointer to int "), IsTrue());
}

TEST_F(ParserSuite, ParseRestrictedPtrWithQualifierExpression) {
  char inputstr[] = "const int * restrict x;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("The restrict qualifier only applies to otherwise "
                            "unqualified pointers."),
              IsTrue());
}

TEST_F(ParserSuite, ParseQualfiedExpression) {
  char inputstr[] = "const int x;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("x is a(n) const int "), IsTrue());
}

TEST_F(ParserSuite, ParseConstPtr) {
  char inputstr[] = "int * const x;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("x is a(n) const pointer to int "), IsTrue());
}

// From https://en.cppreference.com/w/c/language/pointer.html
TEST_F(ParserSuite, ParseConstPtrPtr) {
  char inputstr[] = "int *const npp = &np;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // Website says "non-const pointer to const pointer to non-const int""
  EXPECT_THAT(StdoutMatches("npp is a(n) const pointer to int"), IsTrue());
}

// From https://en.cppreference.com/w/c/language/pointer.html
TEST_F(ParserSuite, ParsePtrArray) {
  char inputstr[] = "int *ap[2] = &a;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // Website says "pointer to array of int""
  EXPECT_THAT(StdoutMatches("ap is a(n) array of 2 pointer to int"), IsTrue());
}

TEST_F(ParserSuite, ParseSimpleArray) {
  char inputstr[] = "const double x[];";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(0));
  EXPECT_THAT(StdoutMatches("x is a(n) array of const double "), IsTrue());
  EXPECT_THAT(parser.ident.array_dimensions[0], Eq(1));
  EXPECT_THAT(parser.ident.last_dimension[0], Eq(UNSPECIFIED));
}

TEST_F(ParserSuite, ParseArrayWithLength) {
  char inputstr[] = "char val[9];";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // pop_stack() decrements array_lengths.
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(0));
  EXPECT_THAT(StdoutMatches("val is a(n) array of 9 char"), IsTrue());
}

TEST_F(ParserSuite, ParseArrayWithTwoDimsOneLength) {
  char inputstr[] = "char val[9][];";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(0));
  EXPECT_THAT(StdoutMatches("val is a(n) array of 9x? char"), IsTrue());
}

TEST_F(ParserSuite, ParseArrayWithTwoLengths) {
  char inputstr[] = "char val[9][11];";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(0));
  EXPECT_THAT(StdoutMatches("val is a(n) array of 9x11 char"), IsTrue());
}

TEST_F(ParserSuite, ParseArrayWithThreeDimTwoLengths) {
  char inputstr[] = "char val[9][11][];";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(0));
  EXPECT_THAT(StdoutMatches("val is a(n) array of 9x11x? char"), IsTrue());
}

TEST_F(ParserSuite, ParseArrayWithThreeLengths) {
  char inputstr[] = "char val[9][11][6];";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.ident.array_lengths[0], Eq(0));
  EXPECT_THAT(StdoutMatches("val is a(n) array of 9x11x6 char"), IsTrue());
}

TEST_F(ParserSuite, ParseArrayWithBadLength) {
  char inputstr[] = "char val[9;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Mismatched array delimiters: [9"), IsTrue());
}

TEST_F(ParserSuite, ParseArrayWithBadLength2) {
  char inputstr[] = "char val]9;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Expression ends with erroneous output: ]9"),
              IsTrue());
}

TEST_F(ParserSuite, ParseArrayWithBadLength3) {
  char inputstr[] = "char val[2x];";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Invalid array length: x"), IsTrue());
}

TEST_F(ParserSuite, ProcessFunctionParamsOnlyVoid) {
  char inputstr[] = "bool is_valid(void);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.has_function_params, IsFalse());
  EXPECT_THAT(StdoutMatches("is_valid is a(n) function which returns bool"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("and takes no params"), IsTrue());
}

TEST_F(ParserSuite, ProcessFunctionParamsOnlyVoidSpaces) {
  char inputstr[] = "bool is_valid( void );";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.has_function_params, IsFalse());
  EXPECT_THAT(StdoutMatches("is_valid is a(n) function which returns bool"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("and takes no params"), IsTrue());
}

TEST_F(ParserSuite, ProcessFunctionParamsVoidWithIdentifier) {
  char inputstr[] = "bool is_valid(void a);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches(
                  "Only pointers or empty parameter lists may have type void"),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ParseFunctionOutputOneParam) {
  char inputstr[] = "double sqrt(const double x);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.has_function_params, IsTrue());
  EXPECT_THAT(StdoutMatches("sqrt is a(n) function which returns double and "
                            "takes param(s) x is a(n) const double"),
              IsTrue());
}

TEST_F(ParserSuite, ParseFunctionOutputOneParamQualifier) {
  char inputstr[] = "extern double sqrt(const double x);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.has_function_params, IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("sqrt is a(n) function which returns double and takes param(s) x is a(n) const double and which has static storage duration and external linkage"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionOutputQualifiedParams) {
  char inputstr[] = "static void iowrite_rep(volatile void *addr, const void "
                    "*buffer, unsigned int count);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.has_function_params, IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("iowrite_rep is a(n) function which returns void and takes param(s) addr is a(n) pointer to volatile void and buffer is a(n) pointer to const void and count is a(n) unsigned int and which has static storage duration and internal linkage"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionOutputIllegalExternParamQualifier) {
  char inputstr[] = "double sqrt(extern double x);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Function parameters cannot be extern"), IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ParseFunctionOutputIllegalStaticParamQualifier) {
  char inputstr[] = "double sqrt(static double x);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Function parameters cannot be static"), IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ParseFunctionOutputLegalVolatileFunctionQualifier) {
  char inputstr[] = "double sqrt(volatile double x);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("sqrt is a(n) function which returns double and "
                            "takes param(s) x is a(n) volatile double"),
              IsTrue());
}

TEST_F(ParserSuite, ParseFunctionOutputLegalInlineFunctionQualifier) {
  char inputstr[] = "inline double sqrt(double x);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("sqrt is a(n) inline function which returns double and takes param(s) x is a(n) double"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionOutputUnsignedLongFunctionReturn) {
  //clang-format off
  char inputstr[] = "static inline unsigned long __cmpxchg(volatile void *ptr, "
                    "unsigned long old, unsigned long new, int size);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches("_cmpxchg is a(n) inline function which returns unsigned "
                    "long int and takes param(s) ptr is a(n) pointer to "
                    "volatile void and old is a(n) unsigned long int and new "
                    "is a(n) unsigned long int and size is a(n) int and which "
                    "has static storage duration and internal linkage"),
      IsTrue());
  //clang-format on
}

TEST_F(ParserSuite, ParseFunctionOutputUnsignedImplicitFunctionReturn) {
  char inputstr[] = "static inline unsigned omap3_l3_decode_cmd(u64 error);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches(""), IsTrue());
}

TEST_F(ParserSuite, ParseFunctionOutputIllegalInlineFunctionParameter) {
  char inputstr[] = "double sqrt(inline double x);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(
      StderrMatches("Functions which are themselves function parameters or are "
                    "members of structs or unions cannot be inline."),
      IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ParseFunctionOutputTwoParams) {
  char inputstr[] = "uint64_t hash(char *key, uint64_t seed);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.has_function_params, IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("hash is a(n) function which returns uint64_t and takes param(s) key is a(n) pointer to char and seed is a(n) uint64_t"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionOutputLeadingWhitespace) {
  char inputstr[] = "double sqrt(   const double x);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.has_function_params, IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("sqrt is a(n) function which returns double and takes param(s) x is a(n) const double"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionOutputNoWhitespace) {
  char inputstr[] = "uint64_t hash(char *key,uint64_t seed);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.has_function_params, IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("hash is a(n) function which returns uint64_t and takes param(s) key is a(n) pointer to char and seed is a(n) uint64_t"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrWithOneParamIdentifier) {
  char inputstr[] = "int (*open) (struct file *dir);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("open is a(n) pointer to a function which returns int and takes param(s) dir is a(n) pointer to struct file"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrWithTwoParamIdentifiers) {
  char inputstr[] = "int (*open) (struct inode *blk, struct file *dir);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("open is a(n) pointer to a function which returns int and takes param(s) blk is a(n) pointer to struct inode and dir is a(n) pointer to struct file"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrWithTwoParamsNoIdentifiers) {
  char inputstr[] = "int (*open) (struct inode *, struct file *);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("open is a(n) pointer to a function which returns int and takes param(s) pointer to struct inode and pointer to struct file"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrWithTwoParamsNoIdentifiersVariantSpaces) {
  char inputstr[] = "int (*open)( struct inode *, struct file *);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("open is a(n) pointer to a function which returns int and takes param(s) pointer to struct inode and pointer to struct file"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrInStructNoParams) {
  char inputstr[] = "struct file { int (*open)(); };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("struct file has member(s) open is a(n) pointer to "
                            "a function which returns int"),
              IsTrue());
  EXPECT_THAT(StdoutMatches("and takes no params"), IsTrue());
}

TEST_F(ParserSuite, ParseFunctionPtrInStructTwoMembersNoParamsPtrFirst) {
  char inputstr[] = "struct file { int (*open)(); int payload; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("struct file has member(s) open is a(n) pointer to a function which returns int"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrInStructTwoMembersNoParamsPtrLast) {
  char inputstr[] = "struct file { int payload; int (*open)(); };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("struct file has member(s) payload is a(n) int and open is a(n) pointer to a function which returns int"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrTwoInStructNoParams) {
  char inputstr[] = "struct file { int (*open)(); int (*read)(); };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("struct file has member(s) open is a(n) pointer to a function which returns int"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches(
                    "and read is a(n) pointer to a function which returns int"),
      IsTrue());
  // clang-format on
  EXPECT_THAT(StdoutMatches("and takes no params"), IsTrue());
}

TEST_F(ParserSuite, ParseFunctionPtrInStructOneParamWithIdentifier) {
  char inputstr[] = "struct file { int (*open)(struct inode *blk); };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("struct file has member(s) open is a(n) pointer to a function which returns int"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrInStructOneParamNoIdentifier) {
  char inputstr[] = "struct file { int (*open)(struct inode *); };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("struct file has member(s) open is a(n) pointer to a function which returns int"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrInStructTwoParamsNoIdentifiers) {
  char inputstr[] =
      "struct file { int (*open)(struct inode *, struct file *); };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("struct file has member(s) open is a(n) pointer to a function which returns int and takes param(s) pointer to struct inode and pointer to struct file"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrsInStructTrailingFunctionParam) {
  char inputstr[] =
      "struct f {int (*open)(); ssize_t (*read)(struct inode *); };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("struct f has member(s) open is a(n) pointer to a "
                            "function which returns int"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("and read is a(n) pointer to a function which returns "
                    "ssize_t and takes param(s) pointer to struct inode "),
      IsTrue());
  EXPECT_THAT(StdoutMatches("and takes no params"), IsTrue());
}

TEST_F(ParserSuite, ParseFunctionPtrsInStructTwoFunctionParamsWithIdentifiers) {
  // clang-format off
  char inputstr[] = "struct fops {int (*open)(struct file *f); ssize_t "
                    "(*read)(struct inode *i); };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("struct fops has member(s) open is a(n) pointer to a function which returns int and takes param(s) f is a(n) pointer to struct file and read is a(n) pointer to a function which returns ssize_t and takes param(s) i is a(n) pointer to struct inode"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrAsFunctionParamNoSubsidiaryParams) {
  // clang-format off
  char inputstr[] = "int heapsort(int (*compar)());";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("heapsort is a(n) function which returns int and takes param(s) compar is a(n) pointer to a function which returns int"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrAsFunctionParamNamedParam) {
  // clang-format off
  char inputstr[] = "int heapsort(int (*compar)(void *a));";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("heapsort is a(n) function which returns int and takes param(s) compar is a(n) pointer to a function which returns int and takes param(s) a is a(n) pointer to void"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrAsFunctionParamAnonymousParam) {
  // clang-format off
  char inputstr[] = "int heapsort(int (*compar)(void *));";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("heapsort is a(n) function which returns int and takes param(s) compar is a(n) pointer to a function which returns int and takes param(s) pointer to void"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrAsFunctionParamWithParams) {
  char inputstr[] = "int heapsort(int (*compar)(const void *, const void *));";
  // clang-format off
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("heapsort is a(n) function which returns int and takes param(s) compar is a(n) pointer to a function which returns int and takes param(s) pointer to const void and pointer to const void"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrAsFirstFunctionParam) {
  // clang-format off
  char inputstr[] = "int sort(int (*compar)(const void *, const void *), const void *a, const void *b);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("sort is a(n) function which returns int and takes param(s) compar is a(n) pointer to a function which returns int and takes param(s) pointer to const void and pointer to const void and a is a(n) pointer to const void and b is a(n) pointer to const void"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrAsLastFunctionParam) {
  char inputstr[] = "int sort(const void *a, const void *b, int "
                    "(*compar)(const void *, const void *));";
  // clang-format off
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("sort is a(n) function which returns int and takes param(s) a is a(n) pointer to const void and b is a(n) pointer to const void and compar is a(n) pointer to a function which returns int and takes param(s) pointer to const void and pointer to const void"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite,
       ParseFunctionPtrAsFunctionParamCompoundTypeParamWithSpaces) {
  // clang-format off
  char inputstr[] = "int heapsort(int (*compar)(struct msg *, struct msg *));";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("heapsort is a(n) function which returns int and takes param(s) compar is a(n) pointer to a function which returns int and takes param(s) pointer to struct msg and pointer to struct msg"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrAsFunctionParamCompoundTypeParamNoSpaces) {
  // clang-format off
  char inputstr[] = "int heapsort(int (*compar)(struct msg*, struct msg*));";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("heapsort is a(n) function which returns int and takes param(s) compar is a(n) pointer to a function which returns int and takes param(s) pointer to struct msg and pointer to struct msg"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseFunctionPtrWithPointerReturnValue) {
  // clang-format off
  char inputstr[] = "struct mtd_info *(*panic_setup_cb)(struct mtd_info *mtd);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("panic_setup_cb is a(n) pointer to a function which returns pointer to struct mtd_info and takes param(s) mtd is a(n) pointer to struct mtd_info"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseUnionSimpleDeclaration) {
  char inputstr[] = "union msi_domain_cookie;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("msi_domain_cookie is a(n) union"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseUnionForwardDeclaration) {
  char inputstr[] = "extern union msi_domain_cookie dcookie;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("dcookie is a(n) union msi_domain_cookie and which has static storage duration and external linkage"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseUnionWithTwoMembersNoInstanceName) {
  char inputstr[] =
      "union short_to_bytes { uint16_t short_val; uint8_t bytes[2]; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("union short_to_bytes has member(s) short_val is a(n) uint16_t and bytes is a(n) array of 2 uint8_t"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseUnionInstanceName) {
  char inputstr[] =
      "union short_to_bytes s_to_b { uint16_t short_val; uint8_t bytes[2];};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("s_to_b is a(n) union short_to_bytes which has member(s) short_val is a(n) uint16_t and bytes is a(n) array of 2 uint8_t"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseUnionTrailingInstanceNameWithSpace) {
  char inputstr[] =
      "union short_to_bytes { uint16_t short_val; uint8_t bytes[2]; } s_to_b;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("s_to_b is a(n) union short_to_bytes which has member(s) short_val is a(n) uint16_t and bytes is a(n) array of 2 uint8_t"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseUnionTrailingInstanceNameNoSpaces) {
  char inputstr[] =
      "union short_to_bytes {uint16_t short_val;uint8_t bytes[2];}s_to_b;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("s_to_b is a(n) union short_to_bytes which has member(s) short_val is a(n) uint16_t and bytes is a(n) array of 2 uint8_t"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseUnionReturnValue) {
  // clang-format off
  char inputstr[] =
      "struct fscrypt_ops { const char *legacy_key_prefix; const union fscrypt_policy *(*get_dummy_policy)(struct super_block *sb)};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("struct fscrypt_ops has member(s) legacy_key_prefix is a(n) pointer to const char and get_dummy_policy is a(n) pointer to a function which returns pointer to const union fscrypt_policy and takes param(s) sb is a(n) pointer to struct super_block"),
              IsTrue());
  // clang-format on
}

// Anonymous unions require  identifiers for each of the individual union
// elements.
TEST_F(ParserSuite, ParseNestedAnonymousUnion) {
  // clang-format off
  char inputstr[] ="struct v { union { int i; char *j; }; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("struct v has member(s) union has member(s) i is a(n) int and j is a(n) pointer to char"),
              IsTrue());
  // clang-format on
}

// Unions cannot have instance names unless they also have compound types.
TEST_F(ParserSuite, ParseNestedUnionCompoundType) {
  // clang-format off
  char inputstr[] = "struct v { union pad { char  c[5]; float f; } p; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("struct v has member(s) p is a(n) union pad which has member(s) c is a(n) array of 5 char and f is a(n) float"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseNestedAnonymousUnionWithLeadingTopLevelIdentifier) {
  // clang-format off
  char inputstr[] = "struct v vee { union { char c[5]; int m; }; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("vee is a(n) struct v which has member(s) union has member(s) c is a(n) array of 5 char and m is a(n) int"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseNestedAnonymousUnionWithTrailingTopLevelIdentifier) {
  // clang-format off
  char inputstr[] = "struct v { union { char c[5]; int m; }; } vee;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("vee is a(n) struct v which has member(s) union has member(s) c is a(n) array of 5 char and m is a(n) int"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseNestedTrailingAnonymousUnion) {
  // clang-format off
  char inputstr[] = "struct v { int m; union { int i; char *j; }; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("struct v has member(s) m is a(n) int and union has member(s) i is a(n) int and j is a(n) pointer to char"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseNestedLeadingAnonymousUnion) {
  // clang-format off
  char inputstr[] = "struct v {  union { int i; char *j; }; int m; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("struct v has member(s) union has member(s) i is a(n) int and j is a(n) pointer to char and m is a(n) int"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseNestedUnionWithTrailing2ndLevelIdentifierFirst) {
  // clang-format off
  char inputstr[] = "struct v { union u { int i; char *j; } obj; int m; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("struct v has member(s) obj is a(n) union u which has member(s) i is a(n) int and j is a(n) pointer to char and m is a(n) int"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite,
       ParseNestedAnonymousUnionWithTrailing2ndLevelIdentifierLast) {
  char inputstr[] = "struct v { int m; union u { int i; char *j; } obj; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(
      StdoutMatches(
          "struct v has member(s) m is a(n) int and obj is a(n) union u which has member(s) i is a(n) int and j is a(n) pointer to char"),
      IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseNestedAnonymousUnionMismatchedDelimiters) {
  char inputstr[] = "struct v { int m; union u ( int i; char *j; } obj; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Unmatched parentheses:  u ( int i"), IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ParseNestedAnonymousUnionMismatchedDelimiters2) {
  char inputstr[] = "struct v { int m; union u { int i; char *j; ) obj; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Expression ends with erroneous output:"),
              IsTrue());
  EXPECT_THAT(StderrMatches("char *j; ) obj;"), IsTrue());
  EXPECT_THAT(StderrMatches("Failed to load last struct or union member union "
                            "u { int i; char *j; ) obj;"),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ParseNestedStructMissingSemicolon) {
  char inputstr[] = "struct v { struct { int i; char *j } obj; int m; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Expression ends with erroneous output:  } obj"),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ParseNestedStructMissingSemicolon2) {
  char inputstr[] = "struct v { struct { int i; char *j; } obj; int m };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Failed to process last struct or union member"),
              IsTrue());
  EXPECT_THAT(StderrMatches("Failed to load last struct or union member"),
              IsTrue());
  EXPECT_THAT(StderrMatches("struct { int i; char *j; } obj; int m"), IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ParseNestedStructLotsOfWhitespace) {
  char inputstr[] =
      "struct v   { struct { int i  ; char *j; } obj  ; int m; } ;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches(
          "struct v has member(s) obj is a(n) struct which has member(s) i is "
          "a(n) int and j is a(n) pointer to char and m is a(n) int"),
      IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ParseNestedStructAnonymousOuterStruct) {
  char inputstr[] = "struct { struct obj { int i; char *j; }; int m; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Malformed or incomplete compound type 'struct'"),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ParseNestedStructAnonymousOuterStructTrailingIdentifer) {
  char inputstr[] = "struct { struct obj { int i; char *j; }; int m; } vee;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Malformed or incomplete compound type 'struct'"),
              IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ParseStructForwardDeclaration) {
  char inputstr[] = "struct list_head list;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("list is a(n) struct list_head"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseStructForwardDeclarationWhitespace) {
  char inputstr[] = "struct   list_head   list;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("list is a(n) struct list_head"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseStructForwardDeclarationNoName) {
  char inputstr[] = "struct *;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("* is not a valid type name."), IsTrue());
}

TEST_F(ParserSuite, ParseEnumWithIdentifierNoEnumerators) {
  char inputstr[] = "enum State state;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("state is a(n) enum State"), IsTrue());
}

TEST_F(ParserSuite, ParseEnumWithIdentifierOneEnumerator) {
  char inputstr[] = "enum State state {GAS};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches("state is a(n) enum State with enum constant(s) GAS"),
      IsTrue());
}

TEST_F(ParserSuite, ParseEnumWithIdentifierOneEnumeratorTrailingInstanceName) {
  char inputstr[] = "enum State {GAS} state;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches("state is a(n) enum State with enum constant(s) GAS"),
      IsTrue());
}

TEST_F(ParserSuite, ParseEnumWithIdentifierOneEnumeratorDoubleInstanceNames) {
  char inputstr[] = "enum State state {GAS} foo;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches("state is a(n) enum State with enum constant(s) GAS"),
      IsTrue());
}

TEST_F(ParserSuite, ParseEnumNoIdentifierThreeEnumerators) {
  char inputstr[] = "enum State {GAS,LIQUID,SOLID};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("enum State has enum constant(s) GAS,LIQUID,SOLID"),
              IsTrue());
}

TEST_F(ParserSuite, ParseEnumNoIdentifierOneEnumerator) {
  char inputstr[] = "enum State {GAS};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.is_declarator_list, IsFalse());
  EXPECT_THAT(StdoutMatches("enum State has enum constant(s) GAS"), IsTrue());
}

TEST_F(ParserSuite, ParseEnumNoIdentifierTwoEnumerators) {
  char inputstr[] = "enum State {GAS, LIQUID };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("enum State has enum constant(s) GAS,LIQUID"),
              IsTrue());
}

TEST_F(ParserSuite, ParseEnumNoIdentifierOneEnumeratorLeadingSpace) {
  char inputstr[] = "enum State { GAS};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("enum State has enum constant(s) GAS"), IsTrue());
}

TEST_F(ParserSuite, ParseEnumNoIdentifierOneEnumeratorTrailingSpace) {
  char inputstr[] = "enum State {GAS };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("enum State has enum constant(s) GAS"), IsTrue());
}

TEST_F(ParserSuite, ParseEnumNoIdentifierOneEnumeratorTrailingSpaceWithComma) {
  char inputstr[] = "enum State {GAS, };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("enum State has enum constant(s) GAS"), IsTrue());
}

TEST_F(ParserSuite, ParseEnumNoIdentifierOneEnumeratorTrailingSpaceWithComma2) {
  char inputstr[] = "enum State {GAS , };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("enum State has enum constant(s) GAS"), IsTrue());
}

TEST_F(ParserSuite, ParseEnumNoIdentifierOneEnumeratorTrailingSpaceWithComma3) {
  char inputstr[] = "enum State {GAS ,};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("enum State has enum constant(s) GAS"), IsTrue());
}

TEST_F(ParserSuite, ParseOneEnumeratorMissingLeadingSpaceInstanceName) {
  char inputstr[] = "enum State state{GAS};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
}

TEST_F(ParserSuite, ParseOneEnumeratorMissingLeadingSpaceNoInstanceName) {
  char inputstr[] = "enum State{GAS=1, LIQUID};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
}

TEST_F(ParserSuite, ParseOneEnumeratorMissingLeadingSpaceTrailingInstanceName) {
  char inputstr[] = "enum State{GAS=1, LIQUID} state;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
}

TEST_F(ParserSuite, ParseEnumWithIdentifierBadFormat) {
  char inputstr[] = "enum State state { GAS ,};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches("state is a(n) enum State with enum constant(s) GAS"),
      IsTrue());
}

TEST_F(ParserSuite, ParseEnumNoIdentifierCommaMadness) {
  char inputstr[] = "enum State state { , , ,};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Enumeration constant list cannot be empty."),
              IsTrue());
}

TEST_F(ParserSuite, ParseForwardDeclarationBadDelim) {
  char inputstr[] = "enum State state {;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Malformed enumerator declaration"), IsTrue());
}

TEST_F(ParserSuite, ParseForwardDeclarationBadDelim2) {
  char inputstr[] = "enum State } state;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Input lacks required identifier or type element."),
              IsTrue());
}

TEST_F(ParserSuite, ParseOneEnumeratorStrayComma) {
  char inputstr[] = "enum State state {,GAS};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Invalid enumerator"), IsTrue());
}

TEST_F(ParserSuite, ParseOneEnumeratorWithAssignment) {
  char inputstr[] = "enum State state { GAS=1,};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches("state is a(n) enum State with enum constant(s) GAS"),
      IsTrue());
}

TEST_F(ParserSuite, ParseOneEnumeratorWithEndingAssignment) {
  char inputstr[] = "enum State state {GAS,LIQUID,SOLID=5};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches(
          "state is a(n) enum State with enum constant(s) GAS,LIQUID,SOLID"),
      IsTrue());
}

TEST_F(ParserSuite, ParseOneEnumeratorWitMiddleAssignment) {
  char inputstr[] = "enum State state {GAS,LIQUID=4,SOLID};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches(
          "state is a(n) enum State with enum constant(s) GAS,LIQUID,SOLID"),
      IsTrue());
}

TEST_F(ParserSuite, ParseOneEnumeratorWithAssignmentNoInstanceName) {
  char inputstr[] = "enum State {GAS=1,};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("enum State has enum constant(s) GAS"), IsTrue());
}

TEST_F(ParserSuite, ParseTwoEnumeratorWithAssignmentNoInstanceName) {
  char inputstr[] = "enum State {GAS=1,LIQUID};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("enum State has enum constant(s) GAS,LIQUID"),
              IsTrue());
}

TEST_F(ParserSuite, ParseOneEnumeratorWithTrailingAssignmentNoInstanceName) {
  char inputstr[] = "enum State {GAS,LIQUID=4};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("enum State has enum constant(s) GAS,LIQUID"),
              IsTrue());
}

TEST_F(ParserSuite, ParseTwoEnumeratorWithAssignmentInstanceNameWhitespace) {
  char inputstr[] = "enum State {GAS,LIQUID=2 ,};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("enum State has enum constant(s) GAS,LIQUID"),
              IsTrue());
}

TEST_F(ParserSuite,
       ParseTwoEnumeratorWithAssignmentInstanceNameWhitespaceComma) {
  char inputstr[] = "enum State state {GAS, LIQUID = 2,};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches(
                  "state is a(n) enum State with enum constant(s) GAS,LIQUID"),
              IsTrue());
}

TEST_F(ParserSuite,
       ParseTwoEnumeratorWithAssignmentInstanceNameWhitespaceComma1) {
  char inputstr[] = "enum State {GAS,LIQUID=2 ,};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("enum State has enum constant(s) GAS,LIQUID"),
              IsTrue());
}

TEST_F(ParserSuite,
       ParseTwoEnumeratorWithAssignmentInstanceNameWhitespaceComma2) {
  char inputstr[] = "enum State {GAS,LIQUID =2,};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("enum State has enum constant(s) GAS,LIQUID"),
              IsTrue());
}

TEST_F(ParserSuite, ParseTwoEnumeratorsBadTrailingInstanceName) {
  char inputstr[] = "enum State {GAS,LIQUID =2} ,x;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Trailing instance name processing failed:  ,x"),
              IsTrue());
}

TEST_F(ParserSuite, ParseStructTwoMembersWithInstanceName) {
  char inputstr[] = "struct node nodelist {int payload; struct node *next;};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(
      StdoutMatches("nodelist is a(n) struct node which has member(s) payload is a(n) int and next is a(n) pointer to struct node"),
      IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseStructTwoMembersWithEnumName) {
  char inputstr[] =
      "struct node nodelist {enum State state; struct node *next;};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(
      StdoutMatches("nodelist is a(n) struct node which has member(s) state is a(n) enum State and next is a(n) pointer to struct node"),
      IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseStructTwoMembersTrailingInstanceName) {
  char inputstr[] = "struct node {int payload; struct node *next;} nodelist;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(
      StdoutMatches("nodelist is a(n) struct node which has member(s) payload is a(n) int and next is a(n) pointer to struct node"),
      IsTrue());
  // clang-format on
  EXPECT_THAT(StdoutMatches("and nodelist is a(n)"), IsFalse());
}

TEST_F(ParserSuite, ParseStructTwoMembersTrailingInstanceNameWithSpace) {
  char inputstr[] = "struct node {int payload; struct node *next; } nodelist;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(
      StdoutMatches("nodelist is a(n) struct node which has member(s) payload is a(n) int and next is a(n) pointer to struct node"),
      IsTrue());
  // clang-format on
  EXPECT_THAT(StdoutMatches("and nodelist is a(n)"), IsFalse());
}

TEST_F(ParserSuite, ParseStructTwoMembersTrailingInstanceNameNoSpaces) {
  char inputstr[] = "struct node {ssize_t payload;struct node *next;}nodelist;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("nodelist is a(n) struct node which has member(s) payload is a(n) ssize_t and next is a(n) pointer to struct node"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseStructTwoMembersNoInstanceName) {
  char inputstr[] = "struct node {int payload; struct node *next;};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("struct node has member(s) payload is a(n) int and next is a(n) pointer to struct node"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseStructTwoMembersNoInstanceNameSpaces) {
  char inputstr[] = "struct node  { int payload; struct node *next; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("struct node has member(s) payload is a(n) int and next is a(n) pointer to struct node"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseStructComplexMembers) {
  char inputstr[] = "struct message {enum priority prio; uint8_t bytes[8];};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("struct message has member(s) prio is a(n) enum priority and bytes is a(n) array of 8 uint8_t"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseStructComplexMembersWithSpaces) {
  char inputstr[] =
      "struct message { enum priority prio; uint8_t bytes[8]; } ;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("struct message has member(s) prio is a(n) enum priority and bytes is a(n) array of 8 uint8_t"),
              IsTrue());
  // clang-format on
}

// It seems unnecessary that the parser can read this input, but since it does
// so correctly, there's no need to make it fail.
TEST_F(ParserSuite, ParseStructOneMemberMissingLeadingSpaceInstanceName) {
  char inputstr[] = "struct node nodelist{int payload;struct node *next;};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("nodelist is a(n) struct node which has member(s) payload is a(n) int and next is a(n) pointer to struct node"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseStructOneMemberMissingLeadingSpaceNoInstanceName) {
  char inputstr[] = "struct node{int payload;};";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
}

TEST_F(ParserSuite,
       ParseStructOneMemberMissingLeadingSpaceTrailingInstanceName) {
  char inputstr[] = "struct node{int payload;}nodelist;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
}

TEST_F(ParserSuite, ParseStructOneMemberMissingSemicolonTrailingInstanceName) {
  char inputstr[] = "struct node {int payload} nodelist;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite,
       ParseStructOneMemberMissingSecondSemicolonTrailingInstanceName) {
  char inputstr[] = "struct node {int payload; struct node *next} nodelist;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, NothingToLoad) {
  char inputstr[] = "=;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Input lacks required elements:"), IsTrue());
}

TEST_F(ParserSuite, LotsOfWhitespace) {
  char inputstr[] = "     ";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Input lacks required elements:"), IsTrue());
}

TEST_F(ParserSuite, ParseTypedef) {
  char inputstr[] = "typedef size_t mm_id_t;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("mm_id_t is a(n) alias for size_t"), IsTrue());
}

TEST_F(ParserSuite, ParseTypedefArray) {
  char inputstr[] = "typedef int A[];";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("A is a(n) alias for array of int"), IsTrue());
}

TEST_F(ParserSuite, ParseTypedefCompoundType) {
  char inputstr[] = "typedef struct list_head list;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(StdoutMatches("list is a(n) alias for struct list_head"),
              IsTrue());
  // clang-format on
}

TEST_F(ParserSuite, ParseTypedefFunction) {
  char inputstr[] = "typedef int proc_handler(const struct ctl_table *ctl);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(
      StdoutMatches("proc_handler is a(n) alias for function which returns int and takes param(s) ctl is a(n) pointer to const struct ctl_table"),
      // clang-format on
      IsTrue());
}

TEST_F(ParserSuite, ParseTypedefFunctionPtr) {
  char inputstr[] = "typedef void(*lan743x_vector_handler)(void *context, u32 "
                    "int_sts, u32 flags);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  // clang-format off
  EXPECT_THAT(
      StdoutMatches("lan743x_vector_handler is a(n) alias for pointer to a function which returns void and takes param(s) context is a(n) pointer to void and int_sts is a(n) u32 and flags is a(n) u32"),
      // clang-format on
      IsTrue());
}

TEST_F(ParserSuite, ParseBitfield) {
  char inputstr[] = "int has_32bit_inodes : 1;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches("has_32bit_inodes is a(n) bitfield of width 1 of type int"),
      IsTrue());
}

TEST_F(ParserSuite, ParseBitfieldInStruct) {
  char inputstr[] = "struct nodes { int has_32bit_inodes : 1; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("struct nodes has member(s) has_32bit_inodes is "
                            "a(n) bitfield of width 1 of type int"),
              IsTrue());
}

TEST_F(ParserSuite, ParseBitfieldInStruct2) {
  char inputstr[] = "struct nodes { int tx:1, rx:3; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches("struct nodes has member(s) rx is a(n) bitfield of width 3 "
                    "and tx is a(n) bitfield of width 1 of type int"),
      IsTrue());
}

TEST_F(ParserSuite, ParseBitfieldInStruct3) {
  char inputstr[] = "struct nodes { int tx, rx:3; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("struct nodes has member(s) rx is a(n) bitfield of "
                            "width 3 and tx is a(n) int"),
              IsTrue());
}

TEST_F(ParserSuite, ParseBitfieldInNestedStruct) {
  char inputstr[] =
      "struct nodes { uint32_t *cookie; struct  { int tx, rx:3; }; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("struct nodes has member(s) cookie is a(n) pointer "
                            "to uint32_t and struct has member(s) rx is a(n) "
                            "bitfield of width 3 and tx is a(n) int"),
              IsTrue());
}

TEST_F(ParserSuite, ParseBitfieldNoSpaces) {
  char inputstr[] = "int has_32bit_inodes:1;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches("has_32bit_inodes is a(n) bitfield of width 1 of type int"),
      IsTrue());
}

TEST_F(ParserSuite, ParseBitfieldList) {
  char inputstr[] = "bool rx_support:1, tx_support:1;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches("tx_support is a(n) bitfield of width 1 and "
                    "rx_support is a(n) bitfield of width 1 of type bool"),
      IsTrue());
}

TEST_F(ParserSuite, ParseBitfieldListInStruct) {
  char inputstr[] = "struct conn { bool rx_support:1, tx_support:1; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches(
          "struct conn has member(s) tx_support is a(n) bitfield of width 1 "
          "and rx_support is a(n) bitfield of width 1 of type bool"),
      IsTrue());
}

TEST_F(ParserSuite, ParseBitfieldBadList) {
  char inputstr[] = ", tx_support:1;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Input lacks required type"), IsTrue());
}

TEST_F(ParserSuite, ParseBitfieldBadWidth) {
  char inputstr[] = "int tx_support:a;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Malformed bitfield specification: :a"), IsTrue());
}

TEST_F(ParserSuite, ParseBitfieldListSpaces) {
  char inputstr[] = "int rx_support : 2 , tx_support : 1;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches("tx_support is a(n) bitfield of width 1 and "
                    "rx_support is a(n) bitfield of width 2 of type int"),
      IsTrue());
}

TEST_F(ParserSuite, ParseBitfieldTooManyColons) {
  char inputstr[] = "unsigned int has_32bit_inodes::1;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Malformed bitfield specification"), IsTrue());
}

TEST_F(ParserSuite, ParseBitfieldNoLength) {
  char inputstr[] = "unsigned int has_32bit_inodes : ;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Malformed bitfield specification"), IsTrue());
}

TEST_F(ParserSuite, ParseBitfieldBadLength) {
  char inputstr[] = "unsigned int has_32bit_inodes : b;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Malformed bitfield specification"), IsTrue());
}

TEST_F(ParserSuite, ParseBitfieldBadType) {
  char inputstr[] = "double strange_bits:8;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Type double does not support bitfields."),
              IsTrue());
}

TEST_F(ParserSuite, ParseBitfieldTooWide) {
  char inputstr[] = "int strange_bits:9;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Bitfield width 9 too wide for integer type."),
              IsTrue());
}

TEST_F(ParserSuite, ParseUnsignedAsType) {
  char inputstr[] = "unsigned irqchip;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("irqchip is a(n) unsigned int"), IsTrue());
}

TEST_F(ParserSuite, ParseUnsignedIncompatibleType) {
  char inputstr[] = "unsigned double irqchip;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(
      StderrMatches("Type double and qualifier unsigned are incompatible"),
      IsTrue());
}

TEST_F(ParserSuite, ParseAtomicIncompatibleType) {
  char inputstr[] = "atomic atomic_bool flag;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches("Type and qualifier cannot both be atomic."),
              IsTrue());
}

TEST_F(ParserSuite, ParseAtomicIncompatibleType2) {
  char inputstr[] = "atomic uint64_t hash(char *key, uint64_t seed);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(
      StderrMatches("Function return values and arrays cannot be atomic."),
      IsTrue());
  release_parser_resources(&parser);
}

TEST_F(ParserSuite, ParseAtomicIncompatibleType3) {
  char inputstr[] = "atomic double val[4];";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(
      StderrMatches("Function return values and arrays cannot be atomic."),
      IsTrue());
}

TEST_F(ParserSuite, ParseSimpleDeclaratorList) {
  char inputstr[] = "const int a, b;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("b is a(n) "), IsTrue());
  EXPECT_THAT(StdoutMatches("and a is a(n) const int"), IsTrue());
}

TEST_F(ParserSuite, ParseDeclaratorListWithPtr) {
  char inputstr[] = "int a, *b=NULL;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("b is a(n) pointer to"), IsTrue());
  EXPECT_THAT(StdoutMatches("and a is a(n) int"), IsTrue());
}

TEST_F(ParserSuite, ParseDeclaratorListWithInitializedEnumLast) {
  char inputstr[] = "enum State fuel, exhaust = GAS;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("exhaust is a(n) "), IsTrue());
  EXPECT_THAT(StdoutMatches("and fuel is a(n) enum State"), IsTrue());
}

TEST_F(ParserSuite, ParseDeclaratorListWithArrayFirst) {
  char inputstr[] = "int a[2], b;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("b is a(n)"), IsTrue());
  EXPECT_THAT(StdoutMatches("and a is a(n) array of 2 int"), IsTrue());
}

TEST_F(ParserSuite, ParseDeclaratorListWithUnspecifiedDimensionFirst) {
  char inputstr[] = "int a[], b;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("b is a(n)"), IsTrue());
  EXPECT_THAT(StdoutMatches("and a is a(n) array of int"), IsTrue());
}

TEST_F(ParserSuite, ParseDeclaratorListWithArraySecond) {
  char inputstr[] = "int a, b[4];";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("b is a(n) array of 4"), IsTrue());
  EXPECT_THAT(StdoutMatches("and a is a(n) int"), IsTrue());
}

TEST_F(ParserSuite, ParseDeclaratorListWithUnspecifiedDimensionSecond) {
  char inputstr[] = "int a, b[];";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("b is a(n) array of"), IsTrue());
  EXPECT_THAT(StdoutMatches("and a is a(n) int"), IsTrue());
}

TEST_F(ParserSuite, ParseDeclaratorListWithArrayMiddle) {
  char inputstr[] = "int a, b[2], c;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("c is a(n)"), IsTrue());
  EXPECT_THAT(StdoutMatches("and b is a(n) array of 2"), IsTrue());
  EXPECT_THAT(StdoutMatches("and a is a(n) int"), IsTrue());
}

TEST_F(ParserSuite, ParseDeclaratorListWithUnspecifiedAndSpecifiedFirst) {
  char inputstr[] = "int a[2][], b;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("b is a(n)"), IsTrue());
  EXPECT_THAT(StdoutMatches("and a is a(n) array of 2x? int"), IsTrue());
}

TEST_F(ParserSuite, ParseDeclaratorListWithUnspecifiedAndSpecifiedLast) {
  char inputstr[] = "int a, b[2][];";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("b is a(n) array of 2x?"), IsTrue());
  EXPECT_THAT(StdoutMatches("and a is a(n) int"), IsTrue());
}

TEST_F(ParserSuite, ParseDeclaratorListBothUnspecified) {
  char inputstr[] = "int a[], b[];";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("b is a(n) array of"), IsTrue());
  EXPECT_THAT(StdoutMatches("and a is a(n) array of int"), IsTrue());
}

TEST_F(ParserSuite, ParseDeclaratorListEnumsInStruct) {
  char inputstr[] = "struct process { enum State fuel, exhaust; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("struct process has member(s) exhaust is a(n) and "
                            "fuel is a(n) enum State"),
              IsTrue());
}

TEST_F(ParserSuite, ParseDeclaratorListConstPointer) {
  char inputstr[] = "int a[], * const b, c:2;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("c is a(n) bitfield of width 2"), IsTrue());
  EXPECT_THAT(StdoutMatches("and b is a(n) const pointer to"), IsTrue());
  EXPECT_THAT(StdoutMatches("and a is a(n) array of int"), IsTrue());
}

TEST_F(ParserSuite, ParseDeclaratorListRestrictPointer) {
  char inputstr[] = "int a[], * restrict b, c:2;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("and b is a(n) restrict pointer to"), IsTrue());
}

TEST_F(ParserSuite, ParseCommentOnly) {
  char inputstr[] = "# struct process { enum State fuel, exhaust; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("The input expression is a comment."), IsTrue());
}

TEST_F(ParserSuite, ParseCommentOnlySlashes) {
  char inputstr[] = "//struct process { enum State fuel, exhaust; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("The input expression is a comment."), IsTrue());
}

TEST_F(ParserSuite, ParseTrailingComment) {
  char inputstr[] =
      "struct process { enum State fuel, exhaust; }; # preliminary";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("struct process has member(s) exhaust is a(n) and "
                            "fuel is a(n) enum State"),
              IsTrue());
}

TEST_F(ParserSuite, ParseTrailingCommentSlashes) {
  char inputstr[] =
      "struct process { enum State fuel, exhaust; }; // preliminary";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("struct process has member(s) exhaust is a(n) and "
                            "fuel is a(n) enum State"),
              IsTrue());
}

TEST_F(ParserSuite, ParseCommentDeclaratorList) {
  char inputstr[] = "# int a, b;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("The input expression is a comment."), IsTrue());
}

TEST_F(ParserSuite, ParseTrailingCommentDeclaratorList) {
  char inputstr[] = "int a, b; # boring";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("b is a(n) and a is a(n) int"), IsTrue());
}

TEST_F(ParserSuite, ParseTrailingCommentDeclaratorListStraySemicolon) {
  char inputstr[] = "int a, b; # boring;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(
      StderrMatches("Expression ends with erroneous output: ; # boring"),
      IsTrue());
}

TEST_F(ParserSuite, ParseDeclaratorListCheckIdentifierList) {
  char inputstr[] = "int a[3][], *b, c : 8;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("Identifier 0:  has dimensions 2 and lengths 1"),
              IsTrue());
  EXPECT_THAT(
      StdoutMatches("Identifier 1:  has no array dimensions or bitfield"),
      IsTrue());
  EXPECT_THAT(StdoutMatches("Identifier 2:  bitfield of width 8"), IsTrue());
}

TEST_F(ParserSuite, ParseDeclaratorListTooManyIdentifiers) {
  char inputstr[] =
      "uint8_t zero, one, two, three, four, five, six, seven, eight;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(parser.num_identifiers, Eq(9));
  EXPECT_THAT(StderrMatches("Too many identifiers for parser: 9"), IsTrue());
}

TEST_F(ParserSuite, ParseIllFormedComment) {
  char inputstr[] = "struct # process { enum State fuel, exhaust; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(
      StderrMatches(
          "# process { enum State fuel, exhaust; } is not a valid type name"),
      IsTrue());
}

TEST_F(ParserSuite, ParseIllFormedCommentSlashes) {
  char inputstr[] = "struct // process { enum State fuel, exhaust; };";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(
      StderrMatches(
          "// process { enum State fuel, exhaust; } is not a valid type name"),
      IsTrue());
}

TEST_F(ParserSuite, ParseContinuationLineNoSemicolon) {
  char inputstr[] = "unsigned int name[] { \\";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(StderrMatches(""), IsTrue());
}

TEST_F(ParserSuite, ParseContinuationLineWithInitialization) {
  char inputstr[] = " int32_t _u8_get_index=1; \\";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("_u8_get_index is a(n) int32_t"), IsTrue());
}

TEST_F(ParserSuite, ParseContinuationLineCompleteNoInitialization) {
  char inputstr[] = " int32_t _u8_get_index; \\";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("_u8_get_index is a(n) int32_t"), IsTrue());
}

TEST_F(ParserSuite, ParseLongUnsignedInt) {
  char inputstr[] =
      "typedef void (*btf_trace_devlink_hwmsg)(void *, const struct devlink *, "
      "bool, long unsigned int, const u8 *, size_t);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches("btf_trace_devlink_hwmsg is a(n) alias for pointer to a "
                    "function which returns void and takes param(s) pointer to "
                    "void and pointer to const struct devlink and bool and "
                    "unsigned long int and pointer to const u8 and size_t"),
      IsTrue());
}

TEST_F(ParserSuite, ParseLongUnsignedNoInt) {
  char inputstr[] =
      "extern long unsigned selinux_restorecon_get_skipped_errors(void);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches("selinux_restorecon_get_skipped_errors is a(n) function "
                    "which returns long unsigned int  and takes no params and "
                    "which has static storage duration and external linkage"),
      IsTrue());
}

TEST_F(ParserSuite, ParseUnsignedLongInt) {
  char inputstr[] =
      "extern unsigned long int stdc_bit_floor_ul (unsigned long int __x);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches(
          "stdc_bit_floor_ul is a(n) function which returns long unsigned int "
          "and takes param(s) __x is a(n) long unsigned int and which has "
          "static storage duration and external linkage"),
      IsTrue());
}

TEST_F(ParserSuite, ParseUnsignedLongNoInt) {
  char inputstr[] = "typedef unsigned long snd_pcm_uframes_t;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches("snd_pcm_uframes_t is a(n) alias for unsigned long int"),
      IsTrue());
}

TEST_F(ParserSuite, ParseLongLongNoInt) {
  char inputstr[] = "volatile unsigned long long _argvec[11];";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(
      StdoutMatches(
          "_argvec is a(n) array of 11 long unsigned volatile long int"),
      IsTrue());
}

TEST_F(ParserSuite, ParseUnsignedShortInt) {
  char inputstr[] = "typedef unsigned short int __u_short_t;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("_u_short_t is a(n) alias for short unsigned int"),
              IsTrue());
}

TEST_F(ParserSuite, ParseSignedChar) {
  char inputstr[] = "typedef signed char               int_fast8_t;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(StdoutMatches("int_fast8_t is a(n) alias for signed char"),
              IsTrue());
}

TEST_F(ParserSuite, ParseSignedFloat) {
  char inputstr[] = "signed float nonsense;";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(
      StderrMatches("Type float and qualifier signed are incompatible."),
      IsTrue());
}

TEST_F(ParserSuite, ParseVariadic) {
  char inputstr[] = "extern long int syscall (long int __sysno, ...);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.is_variadic, IsTrue());
  EXPECT_THAT(
      StdoutMatches("syscall is a(n) variadic function which returns long int "
                    "and takes param(s) __sysno is a(n) long int and which has "
                    "static storage duration and external linkage"),
      IsTrue());
}

// Okay in C23 per https://www.cppreference.com/c/language/variadic
TEST_F(ParserSuite, ParseNoCharsFunctionParams) {
  char inputstr[] = "extern long int syscall (...);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(parser.is_variadic, IsFalse());
  EXPECT_THAT(
      StderrMatches("Expression ends with erroneous output:  syscall (...)"),
      IsTrue());
}

TEST_F(ParserSuite, ParseMoreComplexVariadic) {
  char inputstr[] =
      "extern int execle (const char *__path, const char *__arg, ...);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsTrue());
  EXPECT_THAT(parser.is_variadic, IsTrue());
  EXPECT_THAT(
      StdoutMatches("execle is a(n) variadic function which returns int and "
                    "takes param(s) __path is a(n) pointer to const char and "
                    "__arg is a(n) pointer to const char and which has static "
                    "storage duration and external linkage"),
      IsTrue());
}

TEST_F(ParserSuite, ParseBadVariadicTrailingParam) {
  char inputstr[] =
      "extern long int syscall (long int __sysno, ..., const int version);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(parser.is_variadic, IsFalse());
  EXPECT_THAT(StderrMatches("Unexpected characters found before delimiter: "
                            "..., const int version)"),
              IsTrue());
}

TEST_F(ParserSuite, ParseBadVariadic2) {
  char inputstr[] = "extern long int syscall (long int __sysno, ..., ...);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(parser.is_variadic, IsFalse());
  EXPECT_THAT(
      StderrMatches("Ill-formed variadic function declaration: ..., ..."),
      IsTrue());
}

TEST_F(ParserSuite, ParseBadVariadic3) {
  char inputstr[] = "extern long int syscall (char *start...);";
  ASSERT_THAT(input_parsing_successful(&parser, inputstr), IsFalse());
  EXPECT_THAT(parser.is_variadic, IsFalse());
  EXPECT_THAT(StderrMatches("The declaration of a variadic function uses an "
                            "ellipsis only as the last parameter."),
              IsTrue());
}
