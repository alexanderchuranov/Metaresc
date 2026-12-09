#include <check.h>
#include <metaresc.h>
#include <regression.h>

/*
  As in C, a char array may be filled up to its size without a terminating zero.
  Everything that reads a char array as a string must stop at its size.
*/

typedef char name4_t[4];

TYPEDEF_UNION (abcd_wxyz_t, (int32_t, abcd), (int32_t, wxyz));

/* the discriminator is followed by a non-zero byte, so a string that runs past it names no branch */
TYPEDEF_STRUCT (named_union_t,
                (abcd_wxyz_t, u, , "name"),
                (name4_t, name),
                (char, tail),
                );

START_TEST (full_char_array_discriminator) {
  named_union_t x;
  memset (&x, 0, sizeof (x));
  memcpy (x.name, "wxyz", sizeof (x.name));
  x.u.wxyz = 3;
  x.tail = 'X';

  char * saved = MR_SAVE_CINIT (named_union_t, &x);
  ck_assert_msg (saved != NULL, "save failed");
  ck_assert_msg (strstr (saved, ".wxyz = 3") != NULL, "wrong branch is saved:\n%s", saved);
  MR_FREE (saved);

  ALL_METHODS (ASSERT_SAVE_LOAD, named_union_t, &x);
} END_TEST

/* the char array is the last field, so a read past it leaves the allocated block */
TYPEDEF_STRUCT (last_name_t,
                (int32_t, i),
                (name4_t, name),
                );

START_TEST (full_char_array_hash_cmp) {
  last_name_t * x = MR_CALLOC (1, sizeof (*x));
  last_name_t * y = MR_CALLOC (1, sizeof (*y));
  ck_assert_msg ((x != NULL) && (y != NULL), "out of memory");
  memcpy (x->name, "abcd", sizeof (x->name));
  memcpy (y->name, "abcd", sizeof (y->name));

  ck_assert_msg (0 == MR_CMP_STRUCTS (last_name_t, x, y), "equal char arrays compare as different");
  ck_assert_msg (MR_HASH_STRUCT (last_name_t, x) == MR_HASH_STRUCT (last_name_t, y), "equal char arrays have different hashes");

  memcpy (y->name, "abce", sizeof (y->name));
  ck_assert_msg (MR_CMP_STRUCTS (last_name_t, x, y) < 0, "'abcd' compares as not less than 'abce'");
  memcpy (y->name, "abc", sizeof ("abc"));
  ck_assert_msg (MR_CMP_STRUCTS (last_name_t, x, y) > 0, "'abcd' compares as not greater than 'abc'");

  MR_FREE (x);
  MR_FREE (y);
} END_TEST

/* savers must not copy a char array on the stack */
typedef char huge_name_t[32 << 20];

TYPEDEF_STRUCT (huge_name_struct_t,
                (huge_name_t, name),
                );

/* ASSERT_SAVE_LOAD restores into a variable on the stack, so only save is checked here */
#define ASSERT_SAVE(METHOD, TYPE, X, ...) ({                            \
      mr_rarray_t serialized = MR_SAVE_ ## METHOD ## _RA (TYPE, X);     \
      ck_assert_msg (serialized.data.ptr != NULL, "save for method " #METHOD " on type " #TYPE " failed"); \
      MR_FREE (serialized.data.ptr);                                    \
    })

START_TEST (huge_char_array_save) {
  huge_name_struct_t * x = MR_CALLOC (1, sizeof (*x));
  ck_assert_msg (x != NULL, "out of memory");
  strcpy (x->name, "abc");
  ALL_METHODS (ASSERT_SAVE, huge_name_struct_t, x);
  MR_FREE (x);
} END_TEST

START_TEST (full_char_array_print) {
  char buffer[] = "abcdzzzz";
  name4_t * name = (void*)buffer;
  char printed[sizeof (buffer)] = "";
  FILE * fd = tmpfile ();
  ck_assert_msg (fd != NULL, "tmpfile failed");
  MR_FPRINT (fd, *name);
  rewind (fd);
  ck_assert_msg (fgets (printed, sizeof (printed), fd) != NULL, "nothing printed");
  fclose (fd);
  ck_assert_msg (0 == strcmp (printed, "abcd"), "MR_PRINT of a full char array printed '%s'", printed);
} END_TEST

/* elements of a pointer on char arrays are filled up to their size, so a save that runs past one prints the next ones */
MR_TYPEDEF_DESC_BI (name4_t);

TYPEDEF_STRUCT (name4_ptr_t,
                (name4_t *, names, , "elements of the pointer", { "count" }, "count_field_name"),
                (ssize_t, count),
                (name4_t *, more, , "pointer that save merges with names when they overlap", { "more_count" }, "count_field_name"),
                (ssize_t, more_count),
                );

#define ASSERT_SAVED_BY_ELEMENTS(X) ({                                  \
      ASSERT_SAVED_TEXT_BY_ELEMENTS (X);                                \
      ALL_METHODS (ASSERT_SAVE_LOAD, name4_ptr_t, X);                   \
    })

#define ASSERT_SAVED_TEXT_BY_ELEMENTS(X) ({                             \
      char * saved = MR_SAVE_CINIT (name4_ptr_t, X);                    \
      ck_assert_msg (saved != NULL, "save failed");                     \
      ck_assert_msg ((strstr (saved, "\"abcd\"") != NULL) && (strstr (saved, "\"efgh\"") != NULL) \
                     && (strstr (saved, "\"ij\"") != NULL),           \
                     "elements of the pointer are not saved one by one:\n%s", saved); \
      MR_FREE (saved);                                                  \
    })

START_TEST (full_char_array_pointer) {
  name4_t names[3];
  memset (names, 0, sizeof (names));
  memcpy (names[0], "abcd", sizeof (names[0]));
  memcpy (names[1], "efgh", sizeof (names[1]));
  memcpy (names[2], "ij", sizeof ("ij"));
  name4_ptr_t x = { .names = names, .count = sizeof (names) / sizeof (names[0]) };
  ASSERT_SAVED_BY_ELEMENTS (&x);

  /* more starts before names, save moves the elements of names to more */
  x = (name4_ptr_t){ .names = &names[1], .count = 2, .more = names, .more_count = 3 };
  ASSERT_SAVED_BY_ELEMENTS (&x);

  /* more runs past the end of names, save adds its last element to names;
     only the save is checked: the loaders reject the count of names, which is less than the saved elements */
  x = (name4_ptr_t){ .names = names, .count = 2, .more = &names[1], .more_count = 2 };
  ASSERT_SAVED_TEXT_BY_ELEMENTS (&x);
} END_TEST

#define ASSERT_CINIT_HAS(TYPE, X, ...) ({                                \
      char * saved = MR_SAVE_CINIT (TYPE, X);                           \
      ck_assert_msg (saved != NULL, "save failed");                     \
      char * expected[] = { __VA_ARGS__ };                              \
      int i;                                                            \
      for (i = 0; i < sizeof (expected) / sizeof (expected[0]); ++i)    \
        ck_assert_msg (strstr (saved, expected[i]) != NULL, "%s is not saved:\n%s", expected[i], saved); \
      MR_FREE (saved);                                                  \
    })

TYPEDEF_STRUCT (names3_t,
                (name4_t, n, [3], "full char arrays"),
                (char, tail, [4], "not terminated tail after the array"),
                );

/* the elements of the pointer are saved before the array and moved under it */
TYPEDEF_STRUCT (name4_ptr_into_array_t,
                (name4_t *, p, , "elements of the array of q", { "count" }, "count_field_name"),
                (ssize_t, count),
                (names3_t *, q),
                );

START_TEST (full_char_array_pointer_into_array) {
  names3_t names;
  memcpy (names.n, "abcdefghijkl", sizeof (names.n));
  memcpy (names.tail, "XYZW", sizeof (names.tail));
  int offset, count;
  for (offset = 0; offset < 3; ++offset)
    for (count = 1; offset + count <= 3; ++count)
      {
        name4_ptr_into_array_t x = { .p = &names.n[offset], .count = count, .q = &names };
        ASSERT_CINIT_HAS (name4_ptr_into_array_t, &x, "\"abcd\"", "\"efgh\"", "\"ijkl\"");
        ALL_METHODS (ASSERT_SAVE_LOAD, name4_ptr_into_array_t, &x);
      }
} END_TEST

typedef char name8_t[8];
MR_TYPEDEF_DESC_BI (name8_t);

/* save merges char arrays of different sizes, each element keeps its own size */
TYPEDEF_STRUCT (name4_name8_ptrs_t,
                (name4_t *, name4, , "two last quarters of the block", { "name4_count" }, "count_field_name"),
                (ssize_t, name4_count),
                (name8_t *, name8, , "the whole block", { "name8_count" }, "count_field_name"),
                (ssize_t, name8_count),
                );

START_TEST (full_char_array_pointers_of_different_sizes) {
  char block[] = "abcdefghijklmnopXYZW";
  name4_name8_ptrs_t x = { .name4 = (void*)&block[8], .name4_count = 2, .name8 = (void*)block, .name8_count = 2 };
  ASSERT_CINIT_HAS (name4_name8_ptrs_t, &x, "\"abcdefgh\"", "\"ijklmnop\"", "\"ijkl\"", "\"mnop\"");
  ALL_METHODS (ASSERT_SAVE_LOAD, name4_name8_ptrs_t, &x);
} END_TEST

/* a string longer than the char array or a pointer on char arrays of another size saved before the char arrays it points into is saved as a separate copy */
TYPEDEF_STRUCT (names_and_fields_t,
                (name4_t, n, [3], "char arrays of the size of the string content"),
                (name8_t, a, [2], "char arrays twice bigger than the elements of the pointer"),
                (int32_t, x, , "a field before a char array field"),
                (name8_t, field, , "char array field"),
                (name4_t, last, , "last char array field"),
                );

TYPEDEF_STRUCT (string_into_char_arrays_t,
                (char *, string, , "string saved before the char arrays it points into"),
                (name4_t *, p, , "pointer saved before the char arrays it points into", { "count" }, "count_field_name"),
                (ssize_t, count),
                (names_and_fields_t *, q),
                );

START_TEST (char_arrays_of_other_sizes) {
  names_and_fields_t names;
  memset (&names, 0, sizeof (names));
  memcpy (names.n, "abcdefghij", sizeof ("abcdefghij"));
  memcpy (names.a, "ABCDEFGHIJKLMNOP", sizeof (names.a));
  memcpy (names.field, "01234567", sizeof (names.field));
  memcpy (names.last, "xyz", sizeof ("xyz"));
  /* the last two strings fit into the char arrays and are moved into them */
  char * strings[] = { names.n[0], names.n[1], names.n[2], names.last };
  name4_t * pointers[] = { (void*)names.a[0], (void*)names.a[1], (void*)names.field };
  int i, j;
  for (i = 0; i < sizeof (strings) / sizeof (strings[0]); ++i)
    for (j = 0; j < sizeof (pointers) / sizeof (pointers[0]); ++j)
      {
        string_into_char_arrays_t x = { .string = strings[i], .p = pointers[j], .count = 2, .q = &names };
        ASSERT_CINIT_HAS (string_into_char_arrays_t, &x, "\"abcd\"", "\"efgh\"", "\"ABCDEFGH\"", "\"IJKLMNOP\"", "\"01234567\"");
        if (i >= 2)
          ASSERT_CINIT_HAS (string_into_char_arrays_t, &x, ".string = /* ref = ");
        ALL_METHODS (ASSERT_SAVE_LOAD, string_into_char_arrays_t, &x);
      }
} END_TEST

MAIN_TEST_SUITE ((full_char_array_discriminator, "a char array without a terminating zero selects a union branch"),
                 (full_char_array_print, "MR_PRINT stops at the end of a char array without a terminating zero"),
                 (full_char_array_hash_cmp, "char arrays without a terminating zero are hashed and compared"),
                 (huge_char_array_save, "a large char array is saved without a copy on the stack"),
                 (full_char_array_pointer, "elements of a pointer on char arrays without a terminating zero are saved by their size"),
                 (full_char_array_pointer_into_array, "a pointer into an array of char arrays saved before the array"),
                 (full_char_array_pointers_of_different_sizes, "pointers on char arrays of different sizes into one block"),
                 (char_arrays_of_other_sizes, "a string or a pointer on char arrays of another size saved before the char arrays it points into")
                 );
