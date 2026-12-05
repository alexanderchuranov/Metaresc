#include <check.h>
#include <metaresc.h>
#include <regression.h>
#include <mr_load.h>
#include <mr_stringify.h>
#ifdef HAVE_BISON_FLEX
#include <lexer.h>
#endif /* HAVE_BISON_FLEX */
#include <time.h>

/*
  The type of the data in mr_res_t is defined by the text field `type`, which
  is the discriminator of the union `data`, and the size of the data by
  `mr_size`. The document below is inconsistent in both ways. The size of
  the dynamic array is 1, but the initializer has 8 bytes. And the branch of
  the discriminated union is `uint8_t`, while the data is initialized as an
  array of `uint64_t`. A document like this must be rejected by the loader.
*/

#define MR_RES_CINIT { .type = "uint8_t", .mr_size = 1, .data = { (uint64_t[]){ 0x0123456789ABCDEF } }, }

START_TEST (cinit_load_oversized_resource) {
  char text[] = MR_STRINGIFY_READONLY (MR_RES_CINIT);
  mr_res_t res;
  memset (&res, 0, sizeof (res));

  mr_status_t status = MR_LOAD_CINIT (mr_res_t, text, &res);
  ck_assert_msg (MR_FAILURE == status, "load of a resource with data larger than its size succeeded");

  MR_FREE_RECURSIVELY (mr_res_t, &res);
} END_TEST

/*
  A fixed size array may have a size field in the same way as a pointer.
  The size field limits the number of serialized elements. A serializable
  size field must match the number of loaded elements, and a size field of
  type void is set by the loader.
*/

TYPEDEF_STRUCT (counted_array_t,
                (int32_t, x, [4], "array limited by a count field", { "count" }, "count_field_name"),
                (int, count),
                );

TYPEDEF_STRUCT (sized_array_t,
                (int32_t, x, [4], "array limited by a size field", { "size" }, "size_field_name"),
                (size_t, size),
                );

TYPEDEF_STRUCT (void_counted_array_t,
                (int32_t, x, [4], "array limited by a count field that is not serialized", { "count" }, "count_field_name"),
                VOID (int, count),
                );

START_TEST (sized_array_round_trip) {
  counted_array_t counted = { .x = { 1, 2, 3, 4 }, .count = 2, };
  ALL_METHODS (ASSERT_SAVE_LOAD, counted_array_t, &counted);
  counted.count = 4;
  ALL_METHODS (ASSERT_SAVE_LOAD, counted_array_t, &counted);

  sized_array_t sized = { .x = { 1, 2, 3, 4 }, .size = 3 * sizeof (sized.x[0]), };
  ALL_METHODS (ASSERT_SAVE_LOAD, sized_array_t, &sized);

  void_counted_array_t void_counted = { .x = { 1, 2, 3, 4 }, .count = 3, };
  ALL_METHODS (ASSERT_SAVE_LOAD, void_counted_array_t, &void_counted);
} END_TEST

#define COUNTED_ARRAY_CINIT(COUNT) { .x = { 1, 2, 3 }, .count = COUNT, }

START_TEST (cinit_load_sized_array) {
  char matching[] = MR_STRINGIFY_READONLY (COUNTED_ARRAY_CINIT (3));
  char fewer[] = MR_STRINGIFY_READONLY (COUNTED_ARRAY_CINIT (2));
  char more[] = MR_STRINGIFY_READONLY (COUNTED_ARRAY_CINIT (4));
  counted_array_t counted;

  memset (&counted, 0, sizeof (counted));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_CINIT (counted_array_t, matching, &counted),
                 "load of an array with a matching count field failed");
  memset (&counted, 0, sizeof (counted));
  ck_assert_msg (MR_FAILURE == MR_LOAD_CINIT (counted_array_t, fewer, &counted),
                 "load of an array with more elements than its count field succeeded");
  memset (&counted, 0, sizeof (counted));
  ck_assert_msg (MR_FAILURE == MR_LOAD_CINIT (counted_array_t, more, &counted),
                 "load of an array with fewer elements than its count field succeeded");

  char void_counted_text[] = "{ .x = { 1, 2, 3 } }";
  void_counted_array_t void_counted;
  memset (&void_counted, 0, sizeof (void_counted));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_CINIT (void_counted_array_t, void_counted_text, &void_counted),
                 "load of an array with a void count field failed");
  ck_assert_msg (3 == void_counted.count, "void count field is %d, expected 3", void_counted.count);
} END_TEST

/*
  Elements of arrays and pointers are unions that are discriminated by
  the field of the array or the pointer. The loaded branch must be the one
  that the discriminator selects, in the same way as for a union field.
*/

TYPEDEF_UNION (float_int_t, (float, real), (int32_t, whole));
TYPEDEF_ENUM (float_int_disc_t, (FI_FLOAT, , "real"), (FI_INT, , "whole"));
TYPEDEF_STRUCT (union_field_t, (float_int_t, u, , "disc"), (float_int_disc_t, disc));
TYPEDEF_STRUCT (union_array_t, (float_int_t, arr, [2], "disc"), (float_int_disc_t, disc));
TYPEDEF_STRUCT (union_pointer_t, (float_int_t *, p, , "disc"), (float_int_disc_t, disc));

#define ASSERT_LOAD_STATUS(TYPE, STATUS, ...) ({                        \
      char text[] = MR_STRINGIFY_READONLY (__VA_ARGS__);                \
      TYPE x;                                                           \
      memset (&x, 0, sizeof (x));                                       \
      mr_status_t status = MR_LOAD_CINIT (TYPE, text, &x);              \
      ck_assert_msg (STATUS == status, "load of %s returned %d", text, status); \
      if (MR_SUCCESS == status)                                         \
        MR_FREE_RECURSIVELY (TYPE, &x);                                 \
    })

START_TEST (cinit_load_union_elements_branch) {
  ASSERT_LOAD_STATUS (union_field_t, MR_SUCCESS, { .u = { .real = 1 }, .disc = FI_FLOAT });
  ASSERT_LOAD_STATUS (union_field_t, MR_FAILURE, { .u = { .real = 1 }, .disc = FI_INT });
  ASSERT_LOAD_STATUS (union_array_t, MR_SUCCESS, { .arr = { { .real = 1 }, { .real = 2 } }, .disc = FI_FLOAT });
  ASSERT_LOAD_STATUS (union_array_t, MR_FAILURE, { .arr = { { .real = 1 }, { .real = 2 } }, .disc = FI_INT });
  ASSERT_LOAD_STATUS (union_pointer_t, MR_SUCCESS, { .p = (float_int_t[]){ { .whole = 1 } }, .disc = FI_INT });
  ASSERT_LOAD_STATUS (union_pointer_t, MR_FAILURE, { .p = (float_int_t[]){ { .real = 1 } }, .disc = FI_INT });
} END_TEST

START_TEST (union_elements_round_trip) {
  union_array_t array = { .arr = { { .whole = 1 }, { .whole = 2 } }, .disc = FI_INT, };
  ALL_METHODS (ASSERT_SAVE_LOAD, union_array_t, &array);
  float_int_t value = { .real = 1.5 };
  union_pointer_t pointer = { .p = &value, .disc = FI_FLOAT, };
  ALL_METHODS (ASSERT_SAVE_LOAD, union_pointer_t, &pointer);
} END_TEST

/*
  Rows of a multi dimensional array are parts of a single block, so
  a pointer into a row may refer on data up to the end of the whole array,
  but not further.
*/

TYPEDEF_STRUCT (matrix_ref_t,
                (int32_t, x, [2][3]),
                (int32_t *, p, , "pointer into the matrix", { "n" }, "count_field_name"),
                (int, n),
                );

START_TEST (matrix_cross_row_reference) {
  matrix_ref_t orig = { .x = { { 1, 2, 3 }, { 4, 5, 6 } }, .n = 4, };
  orig.p = &orig.x[0][1];
  ALL_METHODS (ASSERT_SAVE_LOAD, matrix_ref_t, &orig);

  /* x[0][1] is node 5, there are 5 elements up to the end of the matrix */
#define MATRIX_REF_CINIT(N) "{ .x = { { 1, /* ref_idx = 5 */ 2, 3 }, { 4, 5, 6 } }, .p = /* ref = 5 */ NULL, .n = " #N " }"
  char to_the_end[] = MATRIX_REF_CINIT (5);
  char past_the_end[] = MATRIX_REF_CINIT (6);
  matrix_ref_t x;

  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_CINIT (matrix_ref_t, to_the_end, &x), "reference up to the end of the matrix failed");
  ck_assert_msg (x.p == &x.x[0][1], "reference was not set to x[0][1]");
  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_FAILURE == MR_LOAD_CINIT (matrix_ref_t, past_the_end, &x), "reference past the end of the matrix succeeded");
} END_TEST

/*
  A reference index of a document is not a node index. A document may give
  any node any reference index, so the size of a reference must be checked
  against the node that the reference resolves to.
*/

TYPEDEF_STRUCT (ref_idx_t,
                (int32_t, big, [16]),
                (int32_t, small),
                (int32_t *, p, , "pointer on small", { "n" }, "count_field_name"),
                (int, n),
                );

START_TEST (cinit_load_reference_index_is_not_node_index) {
  /* node 2 is big, but the reference index 2 is given to small */
#define REF_IDX_CINIT(N) "{ .big = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 }, " \
    ".small = /* ref_idx = 2 */ 7, .p = /* ref = 2 */ NULL, .n = " #N " }"
  char one[] = REF_IDX_CINIT (1);
  char sixteen[] = REF_IDX_CINIT (16);
  ref_idx_t x;

  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_CINIT (ref_idx_t, one, &x), "reference on a single element failed");
  ck_assert_msg (x.p == &x.small, "reference was not set to small");
  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_FAILURE == MR_LOAD_CINIT (ref_idx_t, sixteen, &x),
                 "reference with the size of big succeeded for small");
} END_TEST

/*
  Size fields may be of any integer type, but the sizes of loaded data are
  of type mr_size_t. A size field must not wrap around or be truncated
  to match the loaded data.
*/

TYPEDEF_STRUCT (wide_count_t,
                (int32_t, arr, [4], "array limited by a 64 bit count field", { "arr_count" }, "count_field_name"),
                (int64_t, arr_count),
                (int32_t *, p, , "pointer with a 64 bit count field", { "p_count" }, "count_field_name"),
                (int64_t, p_count),
                );

START_TEST (cinit_load_wide_count_field) {
  /* 2^32 + 2 is truncated to 2, 2^62 * 4 bytes wraps around to 0 */
  char valid[] = "{ .arr = { 1, 2 }, .arr_count = 2, .p = (int32_t[]){ 1, 2 }, .p_count = 2 }";
  char array_truncated[] = "{ .arr = { 1, 2 }, .arr_count = 4294967298 }";
  char pointer_truncated[] = "{ .p = (int32_t[]){ 1, 2 }, .p_count = 4294967298 }";
  char reference_wrapped[] = "{ .arr = { /* ref_idx = 3 */ 1, 2 }, .arr_count = 2, .p = /* ref = 3 */ NULL, .p_count = 4611686018427387904 }";
  char negative[] = "{ .p = (int32_t[]){ 1, 2 }, .p_count = -2 }";
  wide_count_t x;

  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_CINIT (wide_count_t, valid, &x), "load of 64 bit count fields failed");
  MR_FREE_RECURSIVELY (wide_count_t, &x);
#define ASSERT_WIDE_COUNT_FAILS(TEXT) ({                                \
      memset (&x, 0, sizeof (x));                                       \
      ck_assert_msg (MR_FAILURE == MR_LOAD_CINIT (wide_count_t, TEXT, &x), "load of %s succeeded", TEXT); \
    })
  ASSERT_WIDE_COUNT_FAILS (array_truncated);
  ASSERT_WIDE_COUNT_FAILS (pointer_truncated);
  ASSERT_WIDE_COUNT_FAILS (reference_wrapped);
  ASSERT_WIDE_COUNT_FAILS (negative);
} END_TEST

/*
  Elements of a pointer on a char array type are fixed size char arrays in
  the block of the pointer. The type needs a descriptor (MR_TYPEDEF_DESC_BI),
  otherwise the size of the elements is not known. A string that is longer
  than an element is truncated as for a char array field. It must not grow
  the element in place: an element after the first one is in the middle of
  the block of the pointer.
*/

typedef char ca4_t[4];
MR_TYPEDEF_DESC_BI (ca4_t);

TYPEDEF_STRUCT (ca_ptr_t,
                (ca4_t *, p, , "pointer on char arrays", { "n" }, "count_field_name"),
                (int, n),
                );

TYPEDEF_STRUCT (ca_ref_t,
                string_t s,
                (ca4_t, a),
                (ca4_t *, p, , "a single char array"),
                );

static mr_status_t
load_ca_ptr (char * text, ca_ptr_t * x)
{
  memset (x, 0, sizeof (*x));
  mr_status_t status = MR_LOAD_CINIT (ca_ptr_t, text, x);
  if (MR_SUCCESS != status)
    memset (x, 0, sizeof (*x));
  return (status);
}

START_TEST (char_array_pointer_round_trip) {
  ca_ptr_t ptr = { .p = (ca4_t[]){ "ab", "cde", "" }, .n = 3, };
  ALL_METHODS (ASSERT_SAVE_LOAD, ca_ptr_t, &ptr);

  ca_ref_t ref = { .s = "abc", .a = "xyz", };
  ref.p = &ref.a;
  ALL_METHODS (ASSERT_SAVE_LOAD, ca_ref_t, &ref);
  ref.p = (ca4_t*)ref.s;
  ALL_METHODS (ASSERT_SAVE_LOAD, ca_ref_t, &ref);
} END_TEST

START_TEST (cinit_load_char_array_pointer) {
  char valid[] = "{ .p = (ca4_t[]){ \"ab\", \"cde\" }, .n = 2 }";
  char second_long[] = "{ .p = (ca4_t[]){ \"ab\", \"abcdefghijklmnop\" }, .n = 2 }";
  char first_long[] = "{ .p = (ca4_t[]){ \"abcdefghijklmnop\", \"ab\" }, .n = 2 }";
  char more[] = "{ .p = (ca4_t[]){ \"ab\", \"cd\" }, .n = 3 }";
  char fewer[] = "{ .p = (ca4_t[]){ \"ab\", \"cd\" }, .n = 1 }";
  ca_ptr_t x;

  ck_assert_msg (MR_SUCCESS == load_ca_ptr (valid, &x), "load of %s failed", valid);
  ck_assert_msg ((0 == strcmp (x.p[0], "ab")) && (0 == strcmp (x.p[1], "cde")), "wrong elements loaded from %s", valid);
  MR_FREE_RECURSIVELY (ca_ptr_t, &x);

  ck_assert_msg (MR_SUCCESS == load_ca_ptr (second_long, &x), "load of %s failed", second_long);
  ck_assert_msg ((0 == strcmp (x.p[0], "ab")) && (0 == memcmp (x.p[1], "abcd", sizeof (x.p[1]))),
                 "second element of %s was not truncated", second_long);
  MR_FREE_RECURSIVELY (ca_ptr_t, &x);

  ck_assert_msg (MR_SUCCESS == load_ca_ptr (first_long, &x), "load of %s failed", first_long);
  ck_assert_msg ((0 == memcmp (x.p[0], "abcd", sizeof (x.p[0]))) && (0 == strcmp (x.p[1], "ab")),
                 "first element of %s was not truncated", first_long);
  MR_FREE_RECURSIVELY (ca_ptr_t, &x);

  ck_assert_msg (MR_FAILURE == load_ca_ptr (more, &x), "load of %s succeeded", more);
  ck_assert_msg (MR_FAILURE == load_ca_ptr (fewer, &x), "load of %s succeeded", fewer);
} END_TEST

START_TEST (cinit_load_char_array_reference) {
  /* the content of a string must have at least the size of an element */
  char content[] = "{ .s = /* ref_idx = 1 */ \"abc\", .p = /* ref_content = 1 */ NULL }";
  char content_short[] = "{ .s = /* ref_idx = 1 */ \"ab\", .p = /* ref_content = 1 */ NULL }";
  /* a pointer on a char array may refer on a char array, but not on a string node */
  char char_array[] = "{ .s = \"\", .a = /* ref_idx = 1 */ \"abc\", .p = /* ref = 1 */ NULL }";
  char string[] = "{ .s = /* ref_idx = 1 */ \"abc\", .p = /* ref = 1 */ NULL }";
  ca_ref_t x;

  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_CINIT (ca_ref_t, content, &x), "load of %s failed", content);
  ck_assert_msg ((void*)x.p == (void*)x.s, "pointer was not set to the content of the string");
  MR_FREE_RECURSIVELY (ca_ref_t, &x);

  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_CINIT (ca_ref_t, char_array, &x), "load of %s failed", char_array);
  ck_assert_msg (x.p == &x.a, "pointer was not set to the char array field");
  MR_FREE_RECURSIVELY (ca_ref_t, &x);

  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_FAILURE == MR_LOAD_CINIT (ca_ref_t, content_short, &x), "load of %s succeeded", content_short);
  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_FAILURE == MR_LOAD_CINIT (ca_ref_t, string, &x), "load of %s succeeded", string);
} END_TEST

/*
  A reference keeps the reference index of the document in first_child until
  the references are resolved, so only pointers and strings may be references,
  and a reference can not have child nodes. Otherwise the index is taken for
  the index of the first child node, which may be out of the nodes.
*/
#define ASSERT_TEXT_LOAD_STATUS(METHOD, TYPE, STATUS, TEXT) ({          \
      char text[] = TEXT;                                               \
      TYPE x;                                                           \
      memset (&x, 0, sizeof (x));                                       \
      mr_status_t status = MR_LOAD_ ## METHOD (TYPE, text, &x);         \
      ck_assert_msg (STATUS == status, "load of %s returned %d", TEXT, status); \
      if (MR_SUCCESS == status)                                         \
        MR_FREE_RECURSIVELY (TYPE, &x);                                 \
    })

START_TEST (load_reference_on_non_pointer) {
  /* positive control: a pointer may be a reference */
  ASSERT_TEXT_LOAD_STATUS (CINIT, ref_idx_t, MR_SUCCESS, "{ .small = /* ref_idx = 1 */ 7, .p = /* ref = 1 */ NULL, .n = 1 }");

  ASSERT_TEXT_LOAD_STATUS (CINIT, ref_idx_t, MR_FAILURE, "/* ref = 5 */ 4");
  ASSERT_TEXT_LOAD_STATUS (CINIT, ref_idx_t, MR_FAILURE, "/* ref = 9 */ { .small = 1 }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, ref_idx_t, MR_FAILURE, "{ .small = /* ref = 1 */ 7 }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, ca_ptr_t, MR_FAILURE, "{ .p = /* ref = 9 */ (ca4_t[]){ \"ab\" }, .n = 1 }");
  ASSERT_TEXT_LOAD_STATUS (SCM, ref_idx_t, MR_FAILURE, ";(ref . 11)\n()");
  ASSERT_TEXT_LOAD_STATUS (XML1, ref_idx_t, MR_FAILURE, "<?xml version=\"1.0\"?><ref_idx_t ref=\"11\"><small>1</small></ref_idx_t>");
} END_TEST

/*
  CINIT and SCM read the annotation of a reference after the value. A value with
  elements, or a second annotation, would lose its child nodes to the reference index.
*/
START_TEST (load_reference_after_value) {
  ASSERT_TEXT_LOAD_STATUS (SCM, ref_idx_t, MR_SUCCESS, "(\n;(ref_idx . 5)\n(small . 7)\n;(ref . 5)\n(p . nil)\n(n . 1))");
  ASSERT_TEXT_LOAD_STATUS (CINIT, ref_idx_t, MR_FAILURE, "{ .small = /* ref_idx = 1 */ 7, .p = /* ref = 1 */ (int32_t[]){ 5 }, .n = 1 }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, ref_idx_t, MR_FAILURE, "{ .small = /* ref_idx = 1 */ 7, .p = /* ref_content = 1 */ (int32_t[]){ 5 }, .n = 1 }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, ref_idx_t, MR_FAILURE, "{ .small = /* ref_idx = 1 */ 7, .p = /* ref = 1 */ /* ref = 1 */ NULL, .n = 1 }");
  ASSERT_TEXT_LOAD_STATUS (SCM, ref_idx_t, MR_FAILURE, "(\n;(ref_idx . 5)\n(small . 7)\n;(ref . 5)\n(p . (5))\n(n . 1))");
} END_TEST

/* SCM saves a character as \x%02x; a malformed escape keeps the characters that follow it */
START_TEST (scm_load_hex_escape) {
  struct {
    char * text;
    char * expected;
  } cases[] = {
    { "((s . \"\\x41;z\"))", "Az" },
    { "((s . \"\\x41z\"))", "Az" },
    { "((s . \"\\x414;z\"))", "A4;z" },
  };
  int i;
  for (i = 0; i < sizeof (cases) / sizeof (cases[0]); ++i)
    {
      char text[64];
      ca_ref_t x;
      strcpy (text, cases[i].text);
      memset (&x, 0, sizeof (x));
      ck_assert_msg (MR_SUCCESS == MR_LOAD_SCM (ca_ref_t, text, &x), "load of %s failed", cases[i].text);
      ck_assert_msg ((x.s != NULL) && (0 == strcmp (x.s, cases[i].expected)), "load of %s gave '%s'", cases[i].text, x.s ? x.s : "(null)");
      MR_FREE_RECURSIVELY (ca_ref_t, &x);
    }
} END_TEST

/*
  As in C, a field may be initialized more than once and the last value wins.
  But a field that owns memory (a string or a pointer with elements) can not be
  overwritten: the memory would be lost, or freed twice on a failed load.
  Branches of a union share the memory, and a union has only one branch.
*/
TYPEDEF_UNION (int_str_t, (int32_t, whole), (string_t, text));
TYPEDEF_ENUM (int_str_disc_t, (IS_INT, , "whole"), (IS_STR, , "text"));
TYPEDEF_STRUCT (int_str_field_t, (int_str_t, u, , "disc"), (int_str_disc_t, disc));

START_TEST (load_field_twice) {
  ref_idx_t x;
  char scalars[] = "{ .small = 1, .small = 2 }";
  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_CINIT (ref_idx_t, scalars, &x), "load of %s failed", scalars);
  ck_assert_msg (2 == x.small, "the last value of a field must win");

  ASSERT_TEXT_LOAD_STATUS (CINIT, int_str_field_t, MR_SUCCESS, "{ .u = { .whole = 3 }, .u = { .whole = 4 }, .disc = IS_INT }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, int_str_field_t, MR_FAILURE, "{ .u = { .whole = 3, .text = \"a\" }, .disc = IS_STR }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, ca_ref_t, MR_FAILURE, "{ .s = \"a\", .s = \"b\" }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, ca_ptr_t, MR_FAILURE, "{ .p = (ca4_t[]){ \"a\" }, .p = (ca4_t[]){ \"b\" }, .n = 1 }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, int_str_field_t, MR_FAILURE, "{ .u = { .text = \"a\" }, .u = { .whole = 3 }, .disc = IS_INT }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, int_str_field_t, MR_FAILURE, "{ .u = { .text = \"a\", .whole = 3 }, .disc = IS_INT }");
  ASSERT_TEXT_LOAD_STATUS (SCM, ca_ref_t, MR_FAILURE, "((s . \"a\") (s . \"b\"))");

  /* a reference is set after the document is parsed, and would be freed through the other node */
  ASSERT_TEXT_LOAD_STATUS (CINIT, ca_ref_t, MR_SUCCESS, "{ .s = NULL, .s = /* ref_idx = 1 */ \"abc\", .p = /* ref_content = 1 */ NULL }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, ca_ref_t, MR_FAILURE, "{ .s = /* ref_idx = 1 */ \"abc\", .p = /* ref_content = 1 */ NULL, .p = NULL }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, ref_idx_t, MR_FAILURE, "{ .small = /* ref_idx = 1 */ 7, .p = /* ref = 1 */ NULL, .p = NULL, .n = 1 }");
  ASSERT_TEXT_LOAD_STATUS (JSON, ref_idx_t, MR_FAILURE, "{ \"small\" : 7, \"p\" : 2, \"p\" : null, \"n\" : 1 }");
} END_TEST

/* a numeric escape of XML without the closing ';' is not an escape */
START_TEST (xml1_load_incomplete_escape) {
  char text[] = "<?xml version=\"1.0\"?><ca_ref_t><s>&#x01abcdefghijklmnopqrstuvwxyz</s></ca_ref_t>";
  ca_ref_t x;
  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_XML1 (ca_ref_t, text, &x), "load of %s failed", text);
  ck_assert_msg (x.s && (0 == strcmp (x.s, "&#x01abcdefghijklmnopqrstuvwxyz")), "wrong string loaded from %s", text);
  MR_FREE_RECURSIVELY (ca_ref_t, &x);
} END_TEST

/*
  CINIT saves a control character as an octal escape of 3 digits, which may be followed by a digit.
  XML can not hold control characters, so the other formats are not checked here.
*/
START_TEST (control_char_before_digit_round_trip) {
  ca_ref_t x = { .s = "\0012\0377", .a = "\0029" };
  ASSERT_SAVE_LOAD (CINIT, ca_ref_t, &x);
} END_TEST

/* a conversion of a floating point value out of the range of an integer is undefined */
START_TEST (cinit_load_float_out_of_int_range) {
  ref_idx_t x;
  char in_range[] = "{ .small = 2.0 }";
  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_CINIT (ref_idx_t, in_range, &x), "load of %s failed", in_range);
  ck_assert_msg (2 == x.small, "wrong value loaded from %s", in_range);

  ASSERT_TEXT_LOAD_STATUS (CINIT, ref_idx_t, MR_FAILURE, "{ .small = 1e999 }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, ref_idx_t, MR_FAILURE, "{ .small = -1e999 }");
} END_TEST

TYPEDEF_STRUCT (int_range_t,
                (double, d),
                (int64_t, i64),
                (uint8_t, u8),
                (int8_t, i8),
                );

#define TEN_TO_40 "10000000000000000000000000000000000000000"

/* integer literals are not wrapped around, neither in the literal nor in the field */
START_TEST (load_int_literal_out_of_range) {
  int_range_t x;
  char cinit[] = "{ .d = " TEN_TO_40 ", .i64 = 18446744073709551615, .u8 = -1, .i8 = -128 }";
  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_CINIT (int_range_t, cinit, &x), "load of %s failed", cinit);
  ck_assert_msg ((x.d > 0.999999e40) && (x.d < 1.000001e40), "%s loaded d = %g", cinit, x.d);
  ck_assert_msg ((-1 == x.i64) && (255 == x.u8) && (-128 == x.i8), "wrong values loaded from %s", cinit);

  char json[] = "{ \"d\" : -" TEN_TO_40 " }";
  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_JSON (int_range_t, json, &x), "load of %s failed", json);
  ck_assert_msg ((x.d < -0.999999e40) && (x.d > -1.000001e40), "%s loaded d = %g", json, x.d);

  char scm[] = "(\n(d . " TEN_TO_40 ")\n)";
  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_SCM (int_range_t, scm, &x), "load of %s failed", scm);
  ck_assert_msg ((x.d > 0.999999e40) && (x.d < 1.000001e40), "%s loaded d = %g", scm, x.d);

  ASSERT_TEXT_LOAD_STATUS (CINIT, int_range_t, MR_FAILURE, "{ .u8 = 256 }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, int_range_t, MR_FAILURE, "{ .i8 = -129 }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, int_range_t, MR_FAILURE, "{ .i64 = 18446744073709551617 }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, int_range_t, MR_FAILURE, "{ .i64 = " TEN_TO_40 " }");
  ASSERT_TEXT_LOAD_STATUS (JSON, int_range_t, MR_FAILURE, "{ \"i64\" : " TEN_TO_40 " }");
  ASSERT_TEXT_LOAD_STATUS (SCM, int_range_t, MR_FAILURE, "(\n(u8 . 257)\n)");
  ASSERT_TEXT_LOAD_STATUS (XML1, int_range_t, MR_FAILURE, "<?xml version=\"1.0\"?><int_range_t><u8>257</u8></int_range_t>");
  ASSERT_TEXT_LOAD_STATUS (XML1, int_range_t, MR_FAILURE, "<?xml version=\"1.0\"?><int_range_t><i64>" TEN_TO_40 "</i64></int_range_t>");
} END_TEST

/* indexes of references are not cut to 32 bits, and a node is not both kinds of a reference */
START_TEST (load_reference_index_out_of_range) {
  ASSERT_TEXT_LOAD_STATUS (CINIT, ref_idx_t, MR_FAILURE, "{ .small = /* ref_idx = 4294967297 */ 7, .p = /* ref = 1 */ NULL, .n = 1 }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, ref_idx_t, MR_FAILURE, "{ .small = /* ref_idx = 1 */ 7, .p = /* ref = 4294967297 */ NULL, .n = 1 }");
  ASSERT_TEXT_LOAD_STATUS (SCM, ref_idx_t, MR_FAILURE, "(\n;(ref_idx . 4294967301)\n(small . 7)\n;(ref . 5)\n(p . nil)\n(n . 1))");

#define XML1_REF(SMALL_ATTR, P_ATTR) "<?xml version=\"1.0\"?><ref_idx_t><small " SMALL_ATTR ">7</small><p " P_ATTR "/><n>1</n></ref_idx_t>"
  ASSERT_TEXT_LOAD_STATUS (XML1, ref_idx_t, MR_SUCCESS, XML1_REF ("ref_idx=\"2\"", "ref=\"2\""));
  ASSERT_TEXT_LOAD_STATUS (XML1, ref_idx_t, MR_FAILURE, XML1_REF ("ref_idx=\"4294967298\"", "ref=\"2\""));
  ASSERT_TEXT_LOAD_STATUS (XML1, ref_idx_t, MR_FAILURE, XML1_REF ("ref_idx=\"2\"", "ref=\"4294967298\""));
  ASSERT_TEXT_LOAD_STATUS (XML1, ref_idx_t, MR_FAILURE, XML1_REF ("ref_idx=\"2\"", "ref=\"2\" ref_content=\"2\""));
#ifdef HAVE_LIBXML2
  ASSERT_TEXT_LOAD_STATUS (XML2, ref_idx_t, MR_SUCCESS, XML1_REF ("ref_idx=\"2\"", "ref=\"2\""));
  ASSERT_TEXT_LOAD_STATUS (XML2, ref_idx_t, MR_FAILURE, XML1_REF ("ref_idx=\"4294967298\"", "ref=\"2\""));
  ASSERT_TEXT_LOAD_STATUS (XML2, ref_idx_t, MR_FAILURE, XML1_REF ("ref_idx=\"2\"", "ref=\"2\" ref_content=\"2\""));
#endif /* HAVE_LIBXML2 */
#ifdef HAVE_LIBYAML
  ASSERT_TEXT_LOAD_STATUS (YAML, ref_idx_t, MR_SUCCESS, "---\nsmall: &ref_idx_2 7\np: *ref_idx_2\nn: 1\n...\n");
  ASSERT_TEXT_LOAD_STATUS (YAML, ref_idx_t, MR_FAILURE, "---\nsmall: &ref_idx_4294967298 7\np: *ref_idx_2\nn: 1\n...\n");
  ASSERT_TEXT_LOAD_STATUS (YAML, ref_idx_t, MR_FAILURE, "---\nsmall: &ref_idx_2 7\np: *ref_idx_4294967298\nn: 1\n...\n");
#endif /* HAVE_LIBYAML */
} END_TEST

static size_t largest_calloc = 0;
static void * (*saved_calloc) (const char *, const char *, int, size_t, size_t) = NULL;

static void *
recording_calloc (const char * filename, const char * function, int line, size_t count, size_t size)
{
  if (count * size > largest_calloc)
    largest_calloc = count * size;
  return (saved_calloc (filename, function, line, count, size));
}

TYPEDEF_STRUCT (big_ref_node_t, (int32_t, v), (big_ref_node_t *, next));
TYPEDEF_STRUCT (big_ref_t, (big_ref_node_t, a), (big_ref_node_t, b), (big_ref_node_t *, p));

#define ASSERT_BIG_REF_IDX_LOAD(METHOD, TEXT) ({                        \
      char text[] = TEXT;                                               \
      big_ref_t x;                                                      \
      memset (&x, 0, sizeof (x));                                       \
      largest_calloc = 0;                                               \
      saved_calloc = mr_conf.mr_mem.calloc;                             \
      mr_conf.mr_mem.calloc = recording_calloc;                         \
      mr_status_t status = MR_LOAD_ ## METHOD (big_ref_t, text, &x);    \
      mr_conf.mr_mem.calloc = saved_calloc;                             \
      ck_assert_msg (MR_SUCCESS == status, "load of %s failed", TEXT);  \
      ck_assert_msg (&x.a == x.p, "reference of %s is not resolved", TEXT); \
      ck_assert_msg (largest_calloc < (1 << 20), "load of %s allocated %zu bytes", TEXT, largest_calloc); \
    })

/* memory for resolving references depends on the number of nodes, not on the values of reference indexes */
START_TEST (load_big_reference_index) {
  ASSERT_BIG_REF_IDX_LOAD (CINIT, "{ .a = /* ref_idx = 4000000000 */ { .v = 1 }, .p = /* ref = 4000000000 */ NULL }");
#ifdef HAVE_LIBYAML
  ASSERT_BIG_REF_IDX_LOAD (YAML, "---\na: &ref_idx_4000000000\n  v: 1\np: *ref_idx_4000000000\n...\n");
#endif /* HAVE_LIBYAML */
} END_TEST

#define ASSERT_SAVE_REF_IDX_SET(METHOD, SET) ({                         \
      mr_rarray_t saved = MR_SAVE_ ## METHOD ## _RA (mr_ref_idx_set_t, SET); \
      ck_assert_msg (saved.data.ptr != NULL, "save of mr_ref_idx_set_t with " #METHOD " failed"); \
      MR_FREE (saved.data.ptr);                                         \
    })

/* the set of reference indexes is a registered type: it saves with all its nodes */
START_TEST (ref_idx_set_save) {
  mr_ptrdes_t nodes[4];
  memset (nodes, 0, sizeof (nodes));
  nodes[1].idx = 7;
  nodes[3].idx = 9;
  mr_ra_ptrdes_t ptrs = { .ra = nodes, .size = sizeof (nodes), };
  mr_ref_idx_set_t set;
  ck_assert_msg (MR_SUCCESS == mr_ref_idx_set_new (&set, &ptrs), "mr_ref_idx_set_new failed");
  ck_assert_msg ((4 == set.count) && (3 == mr_ref_idx_set_find (&set, 9)) && (MR_NULL_IDX == mr_ref_idx_set_find (&set, 8)),
                 "wrong set of reference indexes");

  ALL_METHODS (ASSERT_SAVE_REF_IDX_SET, &set);

  char * saved = MR_SAVE_CINIT (mr_ref_idx_set_t, &set);
  ck_assert_msg ((saved != NULL) && (strstr (saved, ".count = 4") != NULL) && (strstr (saved, ".idx = 9") != NULL),
                 "the nodes of the set are not saved:\n%s", saved ? saved : "NULL");
  MR_FREE (saved);
  mr_ref_idx_set_free (&set);
} END_TEST

/* two nodes with the same reference index are an error of the document */
START_TEST (load_duplicate_reference_index) {
  ASSERT_TEXT_LOAD_STATUS (CINIT, ref_idx_t, MR_SUCCESS, "{ .small = /* ref_idx = 2 */ 7, .p = /* ref = 2 */ NULL, .n = /* ref_idx = 3 */ 1 }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, ref_idx_t, MR_FAILURE, "{ .small = /* ref_idx = 2 */ 7, .p = /* ref = 2 */ NULL, .n = /* ref_idx = 2 */ 1 }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, ref_idx_t, MR_FAILURE, "{ .small = /* ref_idx = 3000000000 */ 7, .n = /* ref_idx = 3000000000 */ 1 }");
  ASSERT_TEXT_LOAD_STATUS (SCM, ref_idx_t, MR_SUCCESS, "(\n;(ref_idx . 2)\n(small . 7)\n;(ref . 2)\n(p . nil)\n;(ref_idx . 3)\n(n . 1))");
  ASSERT_TEXT_LOAD_STATUS (SCM, ref_idx_t, MR_FAILURE, "(\n;(ref_idx . 2)\n(small . 7)\n;(ref . 2)\n(p . nil)\n;(ref_idx . 2)\n(n . 1))");
  ASSERT_TEXT_LOAD_STATUS (XML1, ref_idx_t, MR_SUCCESS, "<?xml version=\"1.0\"?><ref_idx_t><small ref_idx=\"2\">7</small><p ref=\"2\"/><n ref_idx=\"3\">1</n></ref_idx_t>");
  ASSERT_TEXT_LOAD_STATUS (XML1, ref_idx_t, MR_FAILURE, "<?xml version=\"1.0\"?><ref_idx_t><small ref_idx=\"2\">7</small><p ref=\"2\"/><n ref_idx=\"2\">1</n></ref_idx_t>");
#ifdef HAVE_LIBYAML
  ASSERT_TEXT_LOAD_STATUS (YAML, ref_idx_t, MR_SUCCESS, "---\nsmall: &ref_idx_2 7\np: *ref_idx_2\nn: &ref_idx_3 1\n...\n");
  ASSERT_TEXT_LOAD_STATUS (YAML, ref_idx_t, MR_FAILURE, "---\nsmall: &ref_idx_2 7\np: *ref_idx_2\nn: &ref_idx_2 1\n...\n");
#endif /* HAVE_LIBYAML */
} END_TEST

TYPEDEF_ENUM (lv_color_t, (LV_RED, = 1), (LV_GREEN, = 2));
TYPEDEF_ENUM (lv_mask_t, ATTRIBUTES ( , "bitmask"), (LV_M1, = 1), (LV_M2, = 2));
TYPEDEF_STRUCT (lv_enum_t, (lv_color_t, color), (lv_mask_t, mask), (int32_t, number));

/* an unknown enum name is an error, as an unknown field name: it used to load as zero */
START_TEST (load_unknown_enum_name) {
  ASSERT_TEXT_LOAD_STATUS (CINIT, lv_enum_t, MR_SUCCESS, "{ .color = LV_GREEN, .mask = LV_M1 | LV_M2, .number = LV_RED }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, lv_enum_t, MR_FAILURE, "{ .color = LV_PURPLE }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, lv_enum_t, MR_FAILURE, "{ .mask = LV_M1 | LV_M9 }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, lv_enum_t, MR_FAILURE, "{ .number = LV_PURPLE }");
  ASSERT_TEXT_LOAD_STATUS (JSON, lv_enum_t, MR_SUCCESS, "{ \"color\" : \"LV_GREEN\" }");
  ASSERT_TEXT_LOAD_STATUS (JSON, lv_enum_t, MR_FAILURE, "{ \"color\" : \"LV_PURPLE\" }");
  ASSERT_TEXT_LOAD_STATUS (XML1, lv_enum_t, MR_SUCCESS, "<?xml version=\"1.0\"?><lv_enum_t><color>LV_GREEN</color></lv_enum_t>");
  ASSERT_TEXT_LOAD_STATUS (XML1, lv_enum_t, MR_FAILURE, "<?xml version=\"1.0\"?><lv_enum_t><color>LV_PURPLE</color></lv_enum_t>");
#ifdef HAVE_LIBYAML
  ASSERT_TEXT_LOAD_STATUS (YAML, lv_enum_t, MR_SUCCESS, "---\ncolor: LV_GREEN\n...\n");
  ASSERT_TEXT_LOAD_STATUS (YAML, lv_enum_t, MR_FAILURE, "---\ncolor: LV_PURPLE\n...\n");
#endif /* HAVE_LIBYAML */
} END_TEST

/*
  The name of an enum is copied to a buffer on the stack, bounded by the
  longest registered name. A value of text is copied to the stack up to the
  length of a number or of the longest name, longer values go to the heap.
*/
TYPEDEF_ENUM (lv_long_t, (LV_A_VERY_LONG_NAME_OF_AN_ENUM_VALUE_THAT_IS_LONGER_THAN_THE_NAMES_OF_THE_LIBRARY, = 3));
TYPEDEF_STRUCT (lv_long_enum_t, (lv_long_t, value), (int32_t, number), (lv_mask_t, mask));

START_TEST (load_long_enum_name) {
  ASSERT_TEXT_LOAD_STATUS (CINIT, lv_long_enum_t, MR_SUCCESS, "{ .value = LV_A_VERY_LONG_NAME_OF_AN_ENUM_VALUE_THAT_IS_LONGER_THAN_THE_NAMES_OF_THE_LIBRARY, .number = LV_A_VERY_LONG_NAME_OF_AN_ENUM_VALUE_THAT_IS_LONGER_THAN_THE_NAMES_OF_THE_LIBRARY }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, lv_long_enum_t, MR_FAILURE, "{ .number = LV_A_VERY_LONG_NAME_OF_AN_ENUM_VALUE_THAT_IS_LONGER_THAN_THE_NAMES_OF_THE_LIBRARY_ }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, lv_long_enum_t, MR_SUCCESS, "{ .number = true }");
  ASSERT_TEXT_LOAD_STATUS (CINIT, lv_long_enum_t, MR_SUCCESS, "{ .number = false }");
  ASSERT_TEXT_LOAD_STATUS (JSON, lv_long_enum_t, MR_SUCCESS, "{ \"value\" : \"LV_A_VERY_LONG_NAME_OF_AN_ENUM_VALUE_THAT_IS_LONGER_THAN_THE_NAMES_OF_THE_LIBRARY\", \"number\" : \"LV_A_VERY_LONG_NAME_OF_AN_ENUM_VALUE_THAT_IS_LONGER_THAN_THE_NAMES_OF_THE_LIBRARY\" }");
  ASSERT_TEXT_LOAD_STATUS (JSON, lv_long_enum_t, MR_FAILURE, "{ \"value\" : \"LV_A_VERY_LONG_NAME_OF_AN_ENUM_VALUE_THAT_IS_LONGER_THAN_THE_NAMES_OF_THE_LIBRARY_\" }");
  ASSERT_TEXT_LOAD_STATUS (XML1, lv_long_enum_t, MR_SUCCESS,
                           "<?xml version=\"1.0\"?><lv_long_enum_t><value>LV_A_VERY_LONG_NAME_OF_AN_ENUM_VALUE_THAT_IS_LONGER_THAN_THE_NAMES_OF_THE_LIBRARY</value></lv_long_enum_t>");
  /* values longer than a name or a number */
  ASSERT_TEXT_LOAD_STATUS (JSON, lv_long_enum_t, MR_SUCCESS,
                           "{ \"mask\" : \"LV_M1 | LV_M2 | LV_M1 | LV_M2 | LV_M1 | LV_M2 | LV_M1 | LV_M2 | LV_M1 | LV_M2 | LV_M1 | LV_M2 | LV_M1 | LV_M2\" }");
  ASSERT_TEXT_LOAD_STATUS (JSON, lv_long_enum_t, MR_SUCCESS,
                           "{ \"number\" : \"00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000007\" }");

  /* a name much longer than any registered one */
  char unknown[1 << 16];
  strcpy (unknown, "{ .number = ");
  size_t prefix = strlen (unknown);
  memset (&unknown[prefix], 'X', sizeof (unknown) - prefix - sizeof (" }"));
  strcpy (&unknown[sizeof (unknown) - sizeof (" }")], " }");
  lv_long_enum_t x;
  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_FAILURE == MR_LOAD_CINIT (lv_long_enum_t, unknown, &x), "a name of %zu characters was loaded", sizeof (unknown));
} END_TEST

typedef char quoted_big_t[3 << 12];

TYPEDEF_STRUCT (quoted_t,
                (char *, str),
                (char *, long_str),
                (char, tag, [8]),
                (quoted_big_t, big),
                (char, c));

static long parser_allocations = 0;
static long loader_allocations = 0;
static void * (*saved_calloc) (const char *, const char *, int, size_t, size_t);

static void *
counting_calloc (const char * filename, const char * function, int line, size_t count, size_t size)
{
  /* the grammars do not copy values with escapes */
  if (strstr (filename, "_load.y"))
    ++parser_allocations;
  if (strstr (filename, "mr_load.c"))
    ++loader_allocations;
  return (saved_calloc (filename, function, line, count, size));
}

#define LOAD_QUOTED(METHOD) ({                                          \
    char * saved = MR_SAVE_ ## METHOD (quoted_t, &orig);                \
    ck_assert_msg (saved != NULL, "save failed for " #METHOD);          \
    static quoted_t x;                                                  \
    saved_calloc = mr_conf.mr_mem.calloc;                               \
    mr_conf.mr_mem.calloc = counting_calloc;                            \
    parser_allocations = 0;                                             \
    loader_allocations = 0;                                             \
    mr_status_t status = MR_LOAD_ ## METHOD (quoted_t, saved, &x);      \
    mr_conf.mr_mem.calloc = saved_calloc;                               \
    ck_assert_msg (MR_SUCCESS == status, "load failed for " #METHOD);   \
    ck_assert_msg ((0 == strcmp (orig.str, x.str)) && (0 == strcmp (orig.long_str, x.long_str)) \
                   && (0 == memcmp (orig.tag, x.tag, sizeof (x.tag))) && (orig.c == x.c) \
                   && (0 == strcmp (orig.big, x.big)),                  \
                   "loaded values differ for " #METHOD);                \
    ck_assert_msg (0 == parser_allocations, "%ld allocations in the parser of " #METHOD, parser_allocations); \
    /* only the strings of the structure, char arrays are decoded in place */ \
    ck_assert_msg (2 == loader_allocations, "%ld allocations in the loader of " #METHOD, loader_allocations); \
    MR_FREE_RECURSIVELY (quoted_t, &x);                                 \
    MR_FREE (saved);                                                    \
  })

START_TEST (quoted_values_load) {
  /* values with escapes that are shorter and longer than a memory page */
  static char long_str[3 << 12];
  size_t i;
  for (i = 0; i < sizeof (long_str) - 1; ++i)
    long_str[i] = "a&<\"\\\n"[i % 6];

  static quoted_t orig = { .str = "<a & \"b\"\\>\n", .tag = "\t", .c = '&' };
  orig.long_str = long_str;
  memcpy (orig.big, long_str, sizeof (orig.big) - 1);
  LOAD_QUOTED (CINIT);
#ifdef HAVE_BISON_FLEX
  LOAD_QUOTED (JSON);
  LOAD_QUOTED (SCM);
  LOAD_QUOTED (XML1);
#endif /* HAVE_BISON_FLEX */
} END_TEST

typedef char quoted_small_t[4];
TYPEDEF_STRUCT (quoted_limits_t,
                (quoted_small_t, small),
                (int32_t, canary),
                (int32_t, number),
                (char, c));

START_TEST (quoted_values_decoded_in_place) {
  quoted_limits_t x;
  /* a char array takes as many decoded chars as fit, and the next field is not overwritten */
  ck_assert_msg (MR_SUCCESS == MR_LOAD_CINIT (quoted_limits_t, "{ .small = \"\\t\\t\\t\\t\\t\\t\", .canary = 7 }", &x), "load failed");
  ck_assert_msg ((0 == memcmp (x.small, "\t\t\t\t", sizeof (x.small))) && (7 == x.canary), "wrong truncation");
#ifdef HAVE_BISON_FLEX
  /* numbers and chars are decoded before they are parsed */
  ck_assert_msg (MR_SUCCESS == MR_LOAD_XML1 (quoted_limits_t, "<?xml version=\"1.0\"?>\n<q><small>a&amp;</small><number>&#x34;&#x32;</number><c>&lt;</c></q>", &x), "load failed");
  ck_assert_msg ((0 == strcmp (x.small, "a&")) && (42 == x.number) && ('<' == x.c), "wrong decoded values");
#endif /* HAVE_BISON_FLEX */
} END_TEST

#ifdef HAVE_BISON_FLEX
START_TEST (unquote_functions_resolved) {
  /* a parser sets the decoder of its strings, and the decoder is serialized by its name */
  struct { mr_status_t (*load) (char *, mr_load_t *); char * text; char * name; } parsers[] = {
    { mr_cinit_load, "{}", "cinit_unquote_str" },
    { mr_json_load, "{}", "json_unquote_str" },
    { mr_scm_load, "()", "scm_unquote_str" },
    { mr_xml1_load, "<?xml version=\"1.0\"?>\n<x></x>", "xml_unquote_string" },
  };
  size_t i;
  mr_conf_init ();
  /* some systems, like Windows without dladdr, can not resolve the name of any function */
  bool resolves_names = (NULL != mr_serialize_func (mr_free_load_values));
  for (i = 0; i < sizeof (parsers) / sizeof (parsers[0]); ++i)
    {
      mr_load_t load = {};
      mr_add_ptr_to_list (&load.ptrs);
      ck_assert_msg (MR_SUCCESS == parsers[i].load (parsers[i].text, &load), "parse failed for %s", parsers[i].name);
      ck_assert_msg ((load.str == parsers[i].text) && (NULL != load.unquote), "the parser did not set the string of %s", parsers[i].name);
      if (resolves_names)
        {
          const char * name = mr_serialize_func (load.unquote);
          ck_assert_msg ((NULL != name) && (0 == strcmp (name, parsers[i].name)),
                         "%s resolved as %s", parsers[i].name, name ? name : "NULL");
        }
      mr_free_load_values (&load.ptrs);
    }
} END_TEST
#endif /* HAVE_BISON_FLEX */

#ifdef HAVE_BISON_FLEX
TYPEDEF_STRUCT (escapes_t, (char *, str));

#define ESCAPES_COUNT (1 << 18)

/* saves a document with a string of a given content, which is written as is */
static char *
escapes_doc (char * saved, char * content, size_t count)
{
  ck_assert_msg (saved != NULL, "save failed");
  char * mark = strstr (saved, "MARK");
  ck_assert_msg (mark != NULL, "no mark in %s", saved);
  size_t length = strlen (content);
  char * doc = MR_CALLOC (1, strlen (saved) + count * length + 1);
  ck_assert_msg (doc != NULL, "out of memory");
  char * end = doc + (mark - saved);
  memcpy (doc, saved, mark - saved);
  size_t i;
  for (i = 0; i < count; ++i, end += length)
    memcpy (end, content, length);
  strcpy (end, mark + strlen ("MARK"));
  MR_FREE (saved);
  return (doc);
}

#define LOAD_ESCAPES(METHOD, CONTENT, DECODED) ({                       \
    escapes_t orig = { .str = "MARK", };                                \
    char * plain = escapes_doc (MR_SAVE_ ## METHOD (escapes_t, &orig), "abcdefgh", ESCAPES_COUNT); \
    char * escaped = escapes_doc (MR_SAVE_ ## METHOD (escapes_t, &orig), CONTENT, ESCAPES_COUNT); \
    escapes_t x;                                                        \
    clock_t start = clock ();                                           \
    ck_assert_msg (MR_SUCCESS == MR_LOAD_ ## METHOD (escapes_t, plain, &x), "load failed for " #METHOD); \
    clock_t plain_time = clock () - start;                              \
    MR_FREE_RECURSIVELY (escapes_t, &x);                                \
    start = clock ();                                                   \
    ck_assert_msg (MR_SUCCESS == MR_LOAD_ ## METHOD (escapes_t, escaped, &x), "load failed for " #METHOD); \
    clock_t escaped_time = clock () - start;                            \
    ck_assert_msg (strlen (x.str) == ESCAPES_COUNT * strlen (DECODED), "wrong length for " #METHOD); \
    size_t i;                                                           \
    for (i = 0; i < ESCAPES_COUNT; ++i)                                 \
      ck_assert_msg (0 == memcmp (&x.str[i * strlen (DECODED)], DECODED, strlen (DECODED)), \
                     "wrong value for " #METHOD " at %zu", i);          \
    /* a load that scans the rest of the document on every escape is thousands of times slower */ \
    ck_assert_msg (escaped_time < 50 * plain_time + CLOCKS_PER_SEC / 10, \
                   "load of escapes is too slow for " #METHOD ": %ld clocks, of a plain string %ld", \
                   (long)escaped_time, (long)plain_time);               \
    MR_FREE_RECURSIVELY (escapes_t, &x);                                \
    MR_FREE (plain);                                                    \
    MR_FREE (escaped);                                                  \
  })

START_TEST (escapes_load_in_linear_time) {
  /* a digit that follows an escape is not a part of it */
  LOAD_ESCAPES (CINIT, "\\1011", "A1");
  LOAD_ESCAPES (JSON, "\\u00411", "A1");
  LOAD_ESCAPES (SCM, "\\x41;1", "A1");
  LOAD_ESCAPES (XML1, "&#x41;1", "A1");
  LOAD_ESCAPES (XML1, "&#65;1", "A1");
} END_TEST
#endif /* HAVE_BISON_FLEX */

START_TEST (xml_unquote_stays_in_substring) {
  /* the text after the substring completes an entity, which must not be read */
  struct { char * text; size_t length; char * expected; } cases[] = {
    { "&lt;", 1, "&" },
    { "&lt;", 3, "&lt" },
    { "&amp;", 4, "&amp" },
    { "&#65;", 1, "&" },
    { "&#65;", 4, "&#65" },
    { "&#x41;", 2, "&#" },
    { "&lt;", 4, "<" },
    { "&#x41;", 6, "A" },
  };
  size_t i;
  for (i = 0; i < sizeof (cases) / sizeof (cases[0]); ++i)
    {
      char out[16];
      mr_substr_t src = { .str = cases[i].text, .length = cases[i].length, };
      mr_substr_t dst = { .str = out, .length = sizeof (out), };
      size_t length = xml_unquote_string (&src, &dst);
      ck_assert_msg ((strlen (cases[i].expected) == length) && (0 == strcmp (out, cases[i].expected)),
                     "%zu chars of %s decoded as %s", cases[i].length, cases[i].text, out);
    }
} END_TEST

#ifdef HAVE_BISON_FLEX
START_TEST (xml1_load_char_unknown_entity) {
  quoted_limits_t x;
  /* a string with an unknown entity is neither a char nor a number */
  ASSERT_TEXT_LOAD_STATUS (XML1, quoted_limits_t, MR_FAILURE, "<?xml version=\"1.0\"?>\n<q><c>a&q</c></q>");
  /* a single '&' is a char */
  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_XML1 (quoted_limits_t, "<?xml version=\"1.0\"?>\n<q><c>&</c></q>", &x), "load failed");
  ck_assert_msg ('&' == x.c, "wrong value loaded");
} END_TEST
#endif /* HAVE_BISON_FLEX */

#ifdef HAVE_BISON_FLEX
START_TEST (names_with_a_huge_difference_of_lengths) {
  /* the names differ in length by a multiple of 2^32, only the start of the longer one is read */
  mr_substr_t name = { .str = "ref_idx", .length = sizeof ("ref_idx") - 1, };
  ck_assert_msg (0 == mr_substrcmp ("ref_idx", &name), "equal names differ");
  ck_assert_msg (0 != mr_substrcmp ("ref", &name), "a prefix is equal to a name");
#if __SIZEOF_SIZE_T__ > 4
  name.length += (size_t)1 << 32;
  ck_assert_msg (0 != mr_substrcmp ("ref_idx", &name), "a name longer by 2^32 characters is equal");
#endif /* __SIZEOF_SIZE_T__ > 4 */
} END_TEST
#endif /* HAVE_BISON_FLEX */

/*
  A failed save or load of a text format reports a single error, and a
  successful one reports none. Warnings are allowed next to them.
*/
TYPEDEF_ENUM (reported_color_t, REPORTED_RED, REPORTED_GREEN);
TYPEDEF_STRUCT (reported_obj_t,
                (char *, str),
                (int8_t, small),
                (reported_color_t, color),
                (int32_t *, ptr, , , { "count" }, "count_field_name"),
                (uint32_t, count),
                (int32_t *, ref));

#ifdef HAVE_LIBXML2
#define REPORTED_XML2(F) F (XML2)
#else /* ! HAVE_LIBXML2 */
#define REPORTED_XML2(F)
#endif /* HAVE_LIBXML2 */
#ifdef HAVE_LIBYAML
#define REPORTED_YAML(F) F (YAML)
#else /* ! HAVE_LIBYAML */
#define REPORTED_YAML(F)
#endif /* HAVE_LIBYAML */
#ifdef HAVE_BISON_FLEX
#define REPORTED_BISON(F) F (CINIT) F (JSON) F (SCM) F (XML1)
#else /* ! HAVE_BISON_FLEX */
#define REPORTED_BISON(F)
#endif /* HAVE_BISON_FLEX */
#define REPORTED_FORMATS(F) REPORTED_BISON (F) REPORTED_XML2 (F) REPORTED_YAML (F)

TYPEDEF_FUNC (char *, reported_save_t, (reported_obj_t *));
TYPEDEF_FUNC (mr_status_t, reported_load_t, (char *, reported_obj_t *));
TYPEDEF_FUNC (void, reported_load_value_t, (char *));

#define REPORTED_FUNCS(METHOD)						\
  static char * reported_save_ ## METHOD (reported_obj_t * x)		\
  {									\
    return (MR_SAVE_ ## METHOD (reported_obj_t, x));			\
  }									\
  static mr_status_t reported_load_ ## METHOD (char * str, reported_obj_t * y) \
  {									\
    return (MR_LOAD_ ## METHOD (reported_obj_t, str, y));		\
  }									\
  static void reported_load_value_ ## METHOD (char * str)		\
  {									\
    reported_obj_t y = MR_LOAD_ ## METHOD (reported_obj_t, str);	\
    MR_FREE_RECURSIVELY (reported_obj_t, &y);				\
  }

REPORTED_FORMATS (REPORTED_FUNCS);

typedef struct {
  char * name;
  reported_save_t save;
  reported_load_t load;
  reported_load_value_t load_value;
} reported_format_t;

#define REPORTED_ROW(METHOD) { #METHOD, reported_save_ ## METHOD, reported_load_ ## METHOD, reported_load_value_ ## METHOD, },
static reported_format_t reported_formats[] = { REPORTED_FORMATS (REPORTED_ROW) };

static int reported_errors;
static long reported_allocations = -1;
static void * (*reported_calloc) (const char *, const char *, int, size_t, size_t);
static void * (*reported_realloc) (const char *, const char *, int, void *, size_t);

static void
reported_msg_handler (const char * file_name, const char * func_name, int line, mr_log_level_t log_level, mr_message_id_t message_id, va_list args)
{
  if (log_level >= MR_LL_ERROR)
    ++reported_errors;
}

static void *
reported_failing_calloc (const char * filename, const char * function, int line, size_t count, size_t size)
{
  return ((0 == reported_allocations--) ? NULL : reported_calloc (filename, function, line, count, size));
}

static void *
reported_failing_realloc (const char * filename, const char * function, int line, void * ptr, size_t size)
{
  return ((0 == reported_allocations--) ? NULL : reported_realloc (filename, function, line, ptr, size));
}

/* loads a document and checks that a failed load reports a single error, and a successful one nothing */
static mr_status_t
reported_check_load (reported_format_t * format, char * doc, char * what)
{
  reported_obj_t y;
  reported_errors = 0;
  mr_status_t status = format->load (doc, &y);
  reported_allocations = -1;
  ck_assert_msg (reported_errors == (MR_SUCCESS != status), "%s: %d errors for a load with status %d: %s",
                 format->name, reported_errors, (int)status, what);
  if (MR_SUCCESS == status)
    MR_FREE_RECURSIVELY (reported_obj_t, &y);
  return (status);
}

/* a load that must fail */
static void
reported_check_failure (reported_format_t * format, char * doc)
{
  ck_assert_msg (MR_SUCCESS != reported_check_load (format, doc, doc ? doc : "NULL"), "%s: loaded %s", format->name, doc ? doc : "NULL");
  reported_errors = 0;
  format->load_value (doc);
  ck_assert_msg (1 == reported_errors, "%s: %d errors for a load by value of %s", format->name, reported_errors, doc ? doc : "NULL");
}

/* replaces the first occurrence of a substring */
static char *
reported_replace (char * str, char * old, char * new)
{
  char * found = strstr (str, old);
  ck_assert_msg (NULL != found, "'%s' is not found in %s", old, str);
  char * result = calloc (strlen (str) + strlen (new) + 1, sizeof (*result));
  ck_assert (NULL != result);
  memcpy (result, str, found - str);
  strcat (result, new);
  strcat (result, found + strlen (old));
  return (result);
}

START_TEST (text_single_error_per_failed_call) {
  int32_t numbers[] = { 1, 2 };
  reported_obj_t x = { .str = "string", .small = -3, .color = REPORTED_GREEN, .ptr = numbers, .count = 2, .ref = &numbers[1], };

  mr_conf_init ();
  mr_msg_handler_t save_msg_handler = mr_conf.msg_handler;
  reported_calloc = mr_conf.mr_mem.calloc;
  reported_realloc = mr_conf.mr_mem.realloc;
  mr_conf.msg_handler = reported_msg_handler;

  size_t i;
  for (i = 0; i < sizeof (reported_formats) / sizeof (reported_formats[0]); ++i)
    {
      reported_format_t * format = &reported_formats[i];

      reported_errors = 0;
      ck_assert (NULL == format->save (NULL));
      ck_assert_msg (1 == reported_errors, "%s: %d errors for a save of NULL", format->name, reported_errors);

      reported_errors = 0;
      char * doc = format->save (&x);
      ck_assert (NULL != doc);
      ck_assert_msg (0 == reported_errors, "%s: %d errors for a save", format->name, reported_errors);
      ck_assert (MR_SUCCESS == reported_check_load (format, doc, doc));

      reported_check_failure (format, NULL);
      reported_check_failure (format, "{");
      reported_check_failure (format, "}");

      /* an unknown name of an enum */
      char * bad = reported_replace (doc, "REPORTED_GREEN", "REPORTED_BLUE");
      reported_check_failure (format, bad);
      free (bad);

      /* every prefix of the document */
      size_t length = strlen (doc), n;
      for (n = 0; n < length; ++n)
        {
          char * prefix = strndup (doc, n);
          reported_check_load (format, prefix, prefix);
          free (prefix);
        }

      mr_conf.mr_mem.calloc = reported_failing_calloc;
      mr_conf.mr_mem.realloc = reported_failing_realloc;

      mr_status_t status = MR_FAILURE;
      for (n = 0; MR_SUCCESS != status; ++n)
        {
          reported_allocations = n;
          status = reported_check_load (format, doc, "failed allocation");
        }

      char * saved = NULL;
      for (n = 0; NULL == saved; ++n)
        {
          reported_errors = 0;
          reported_allocations = n;
          saved = format->save (&x);
          reported_allocations = -1;
          ck_assert_msg (reported_errors == (NULL == saved), "%s: %d errors for a save, failed allocation %zu", format->name, reported_errors, n);
        }
      /* a document is not returned in parts */
      ck_assert_msg (0 == strcmp (doc, saved), "%s: failed allocation %zu gives %s", format->name, n - 1, saved);
      MR_FREE (saved);
      MR_FREE (doc);

      mr_conf.mr_mem.calloc = reported_calloc;
      mr_conf.mr_mem.realloc = reported_realloc;
    }

#ifdef HAVE_BISON_FLEX
  reported_format_t cinit = { "CINIT", reported_save_CINIT, reported_load_CINIT, reported_load_value_CINIT, };
  reported_format_t json = { "JSON", reported_save_JSON, reported_load_JSON, reported_load_value_JSON, };
  reported_format_t scm = { "SCM", reported_save_SCM, reported_load_SCM, reported_load_value_SCM, };
  reported_format_t xml1 = { "XML1", reported_save_XML1, reported_load_XML1, reported_load_value_XML1, };

  /* a number with nested content */
  reported_check_failure (&cinit, "{.small = {1}}");
  reported_check_failure (&json, "{\"small\": [1]}");
  /* wrong types of operands of an expression */
  reported_check_failure (&cinit, "{.small = 1.5 % 2}");
  reported_check_failure (&cinit, "{.small = 1 + (1.5 % 2) * 3}");
  reported_check_failure (&cinit, "{.small = REPORTED_BLUE | 1}");
  /* a division by zero is a warning */
  ck_assert (MR_SUCCESS == reported_check_load (&cinit, "{.small = 1 / 0}", "division by zero"));
  /* wrong reference indexes */
  reported_check_failure (&cinit, "{.ref = /* ref = 99999999999999999999 */ 0}");
  reported_check_failure (&scm, "(; (ref . 99999999999999999999)\n)");
  reported_check_failure (&xml1, "<?xml version=\"1.0\"?>\n<_ ref=\"x\"></_>");
  reported_check_failure (&xml1, "<?xml version=\"1.0\"?>\n<_ ref=\"1\" ref=\"1\"></_>");
#endif /* HAVE_BISON_FLEX */

#ifdef HAVE_LIBXML2
  reported_format_t xml2 = { "XML2", reported_save_XML2, reported_load_XML2, reported_load_value_XML2, };
  reported_check_failure (&xml2, "<?xml version=\"1.0\"?>\n<_ ref=\"x\"></_>");
#endif /* HAVE_LIBXML2 */

#ifdef HAVE_LIBYAML
  reported_format_t yaml = { "YAML", reported_save_YAML, reported_load_YAML, reported_load_value_YAML, };
  reported_check_failure (&yaml, "small:\n- 1\n");
  reported_check_failure (&yaml, "ptr: &ref_idx_99999999999999999999 []\n");
  reported_check_failure (&yaml, "? [small]\n: 1\n");
#endif /* HAVE_LIBYAML */

  mr_conf.msg_handler = save_msg_handler;
} END_TEST

MAIN_TEST_SUITE ((cinit_load_reference_index_is_not_node_index, "size of a reference is checked against the node it resolves to"),
                 (load_duplicate_reference_index, "two nodes with the same reference index are rejected"),
                 (ref_idx_set_save, "the set of reference indexes is serializable"),
                 (load_unknown_enum_name, "an unknown enum name is rejected"),
                 (load_long_enum_name, "enum names are bounded by the longest registered name"),
                 (load_big_reference_index, "a large reference index does not allocate memory in proportion to it"),
                 (load_int_literal_out_of_range, "integers out of the range of the literal or of the field are rejected"),
                 (load_reference_index_out_of_range, "reference indexes out of 32 bits and double references are rejected"),
                 (load_reference_on_non_pointer, "only pointers and strings without child nodes may be references"),
                 (load_reference_after_value, "a reference annotation after a value with child nodes is rejected"),
                 (scm_load_hex_escape, "a malformed hex escape of SCM keeps the following characters"),
                 (load_field_twice,"a field that owns memory can not be loaded twice"),
                 (xml1_load_incomplete_escape, "an incomplete numeric escape of XML is loaded as text"),
                 (control_char_before_digit_round_trip, "a control character followed by a digit is saved and loaded"),
                 (cinit_load_float_out_of_int_range, "a floating point value out of the range of an integer is rejected"),
                 (char_array_pointer_round_trip, "pointers on char array types are saved and loaded"),
                 (cinit_load_char_array_pointer, "elements of pointers on char arrays are fixed size"),
                 (cinit_load_char_array_reference, "references of pointers on char arrays are checked"),
                 (cinit_load_wide_count_field, "size fields are not truncated or wrapped around"),
                 (matrix_cross_row_reference, "pointer into a row of a matrix may refer on the following rows"),
                 (cinit_load_union_elements_branch, "union elements of arrays and pointers must be loaded as the discriminated branch"),
                 (union_elements_round_trip, "union elements of arrays and pointers are saved and loaded"),
                 (cinit_load_oversized_resource, "load of a resource with data larger than its size fails"),
                 (sized_array_round_trip, "arrays limited by a size field are saved and loaded"),
                 (cinit_load_sized_array, "size field of a loaded array must match the number of elements"),
                 (quoted_values_load, "values with escapes are decoded when they are loaded"),
                 (quoted_values_decoded_in_place, "values with escapes are limited by the destination")
                 , (xml_unquote_stays_in_substring, "XML entities are not read beyond a substring")
                 , (text_single_error_per_failed_call, "a failed save or load of a text format reports a single error")
#ifdef HAVE_BISON_FLEX
                 , (unquote_functions_resolved, "unquote functions of the parsers are resolved by name")
                 , (names_with_a_huge_difference_of_lengths, "names longer than 2^32 characters are not truncated in comparison")
                 , (escapes_load_in_linear_time, "time of a load does not grow quadratically with the number of escapes")
                 , (xml1_load_char_unknown_entity, "a char with an unknown XML entity is rejected")
#endif /* HAVE_BISON_FLEX */
                 );
