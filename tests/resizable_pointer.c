#include <check.h>
#include <metaresc.h>
#include <regression.h>

#define CMP_RPTR_SIZE(TYPE, X, Y, ...) (((X)->size != (Y)->size) || memcmp ((X)->data, (Y)->data, (X)->size))
#define CMP_RPTR_COUNT(TYPE, X, Y, ...) (((X)->count != (Y)->count) || memcmp ((X)->data, (Y)->data, sizeof ((X)->data[0]) * (X)->count))

/********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_size_t,
                (int32_t *, data, , , { "size" }, "size_field_name"),
                int size,
                );

START_TEST (resizable_array_size) {
  resizable_array_size_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .size = 2 * sizeof (orig.data[0]),
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_size_t, &orig, CMP_RPTR_SIZE);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_count_t,
                (int32_t *, data, , , { "count" }, "count_field_name"),
                int count,
                );

START_TEST (resizable_array_count) {
  resizable_array_count_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .count = 2,
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_count_t, &orig, CMP_RPTR_COUNT);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_size_as_bool_t,
                (int8_t *, data, , , { "size" }, "size_field_name"),
                bool size,
                );

START_TEST (resizable_array_size_as_bool) {
  resizable_array_size_as_bool_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, },
      .size = 1 * sizeof (orig.data[0]),
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_size_as_bool_t, &orig, CMP_RPTR_SIZE);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_count_as_bool_t,
                (int32_t *, data, , , { "count" }, "count_field_name"),
                bool count,
                );

START_TEST (resizable_array_count_as_bool) {
  resizable_array_count_as_bool_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, },
      .count = 1,
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_count_as_bool_t, &orig, CMP_RPTR_COUNT);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_size_as_int8_t,
                (int8_t *, data, , , { "size" }, "size_field_name"),
                int8_t size,
                );

START_TEST (resizable_array_size_as_int8) {
  resizable_array_size_as_int8_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .size = 2 * sizeof (orig.data[0]),
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_size_as_int8_t, &orig, CMP_RPTR_SIZE);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_count_as_int8_t,
                (int8_t *, data, , , { "count" }, "count_field_name"),
                int8_t count,
                );

START_TEST (resizable_array_count_as_int8) {
  resizable_array_count_as_int8_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .count = 2,
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_count_as_int8_t, &orig, CMP_RPTR_COUNT);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_size_as_int16_t,
                (int8_t *, data, , , { "size" }, "size_field_name"),
                int16_t size,
                );

START_TEST (resizable_array_size_as_int16) {
  resizable_array_size_as_int16_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .size = 2 * sizeof (orig.data[0]),
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_size_as_int16_t, &orig, CMP_RPTR_SIZE);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_count_as_int16_t,
                (int8_t *, data, , , { "count" }, "count_field_name"),
                int16_t count,
                );

START_TEST (resizable_array_count_as_int16) {
  resizable_array_count_as_int16_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .count = 2,
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_count_as_int16_t, &orig, CMP_RPTR_COUNT);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_size_as_int32_t,
                (int8_t *, data, , , { "size" }, "size_field_name"),
                int32_t size,
                );

START_TEST (resizable_array_size_as_int32) {
  resizable_array_size_as_int32_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .size = 2 * sizeof (orig.data[0]),
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_size_as_int32_t, &orig, CMP_RPTR_SIZE);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_count_as_int32_t,
                (int8_t *, data, , , { "count" }, "count_field_name"),
                int32_t count,
                );

START_TEST (resizable_array_count_as_int32) {
  resizable_array_count_as_int32_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .count = 2,
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_count_as_int32_t, &orig, CMP_RPTR_COUNT);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_size_as_int64_t,
                (int8_t *, data, , , { "size" }, "size_field_name"),
                int64_t size,
                );

START_TEST (resizable_array_size_as_int64) {
  resizable_array_size_as_int64_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .size = 2 * sizeof (orig.data[0]),
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_size_as_int64_t, &orig, CMP_RPTR_SIZE);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_count_as_int64_t,
                (int8_t *, data, , , { "count" }, "count_field_name"),
                int64_t count,
                );

START_TEST (resizable_array_count_as_int64) {
  resizable_array_count_as_int64_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .count = 2,
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_count_as_int64_t, &orig, CMP_RPTR_COUNT);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_size_as_bitfield_t,
                (int8_t *, data, , , { "size" }, "size_field_name"),
                (int8_t, size, :3),
                );

START_TEST (resizable_array_size_as_bitfield) {
  resizable_array_size_as_bitfield_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .size = 2 * sizeof (orig.data[0]),
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_size_as_bitfield_t, &orig, CMP_RPTR_SIZE);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_count_as_bitfield_t,
                (int8_t *, data, , , { "count" }, "count_field_name"),
                (int8_t, count, :3),
                );

START_TEST (resizable_array_count_as_bitfield) {
  resizable_array_count_as_bitfield_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .count = 2,
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_count_as_bitfield_t, &orig, CMP_RPTR_COUNT);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_ENUM (array_size_t,
              (ZERO, = 0),
              (ONE, = sizeof (int8_t)),
              (TWO, = 2 * sizeof (int8_t)),
              );

TYPEDEF_STRUCT (resizable_array_size_as_enum_t,
                (int8_t *, data, , , { "size" }, "size_field_name"),
                (array_size_t, size),
                );

START_TEST (resizable_array_size_as_enum) {
  resizable_array_size_as_enum_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .size = TWO,
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_size_as_enum_t, &orig, CMP_RPTR_SIZE);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_ENUM (array_count_t,
              (CNT_ZERO, = 0),
              (CNT_ONE, = 1),
              (CNT_TWO, = 2),
              );

TYPEDEF_STRUCT (resizable_array_count_as_enum_t,
                (int8_t *, data, , , { "count" }, "count_field_name"),
                (array_count_t, count),
                );

START_TEST (resizable_array_count_as_enum) {
  resizable_array_count_as_enum_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .count = CNT_TWO,
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_count_as_enum_t, &orig, CMP_RPTR_COUNT);
} END_TEST

  /********************************************************************************************************/

#define CMP_RPTR_SIZEPTR(TYPE, X, Y, ...) ((*(X)->size != *(Y)->size) || memcmp ((X)->data, (Y)->data, *(X)->size))

TYPEDEF_STRUCT (resizable_array_size_as_int_ptr_t,
                (int8_t *, data, , , { "size" }, "size_field_name"),
                (int *, size),
                );

START_TEST (resizable_array_size_as_int_ptr) {
  resizable_array_size_as_int_ptr_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .size = (int[]) { 2 * sizeof (orig.data[0]) },
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_size_as_int_ptr_t, &orig, CMP_RPTR_SIZEPTR);
} END_TEST

  /********************************************************************************************************/

#define CMP_RPTR_COUNTPTR(TYPE, X, Y, ...) ((*(X)->count != *(Y)->count) || memcmp ((X)->data, (Y)->data, *(X)->count * sizeof ((X)->data[0])))

TYPEDEF_STRUCT (resizable_array_count_as_int_ptr_t,
                (int8_t *, data, , , { "count" }, "count_field_name"),
                (int *, count),
                );

START_TEST (resizable_array_count_as_int_ptr) {
  resizable_array_count_as_int_ptr_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .count = (int[]) { 2 },
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_count_as_int_ptr_t, &orig, CMP_RPTR_COUNTPTR);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_without_size_t,
                (int8_t *, data, , , { "size" }, "size_field_name"),
                VOID (int, size),
                );

START_TEST (resizable_array_without_size) {
  resizable_array_without_size_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .size = 2 * sizeof (orig.data[0]),
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_without_size_t, &orig, CMP_RPTR_SIZE);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_without_count_t,
                (int8_t *, data, , , { "count" }, "count_field_name"),
                VOID (int, count),
                );

START_TEST (resizable_array_without_count) {
  resizable_array_without_count_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .count = 2,
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_without_count_t, &orig, CMP_RPTR_COUNT);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_size_casted_by_offset_t,
                (int8_t *, data, , , { .size_field_offset = offsetof (resizable_array_size_casted_by_offset_t, size) }, "size_field_offset"),
                int size,
                );

START_TEST (resizable_array_size_casted_by_offset) {
  resizable_array_size_casted_by_offset_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .size = 2 * sizeof (orig.data[0]),
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_size_casted_by_offset_t, &orig, CMP_RPTR_SIZE);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_count_casted_by_offset_t,
                (int8_t *, data, , , { .count_field_offset = offsetof (resizable_array_count_casted_by_offset_t, count) }, "count_field_offset"),
                int count,
                );

START_TEST (resizable_array_count_casted_by_offset) {
  resizable_array_count_casted_by_offset_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .count = 2,
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_count_casted_by_offset_t, &orig, CMP_RPTR_COUNT);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_without_size_casted_by_offset_t,
                (int8_t *, data, , , { .size_field_offset = offsetof (resizable_array_without_size_casted_by_offset_t, size) }, "size_field_offset"),
                VOID (int, size),
                );

START_TEST (resizable_array_without_size_casted_by_offset) {
  resizable_array_without_size_casted_by_offset_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .size = 2 * sizeof (orig.data[0]),
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_without_size_casted_by_offset_t, &orig, CMP_RPTR_SIZE);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_without_count_casted_by_offset_t,
                (int8_t *, data, , , { .count_field_offset = offsetof (resizable_array_without_count_casted_by_offset_t, count) }, "count_field_offset"),
                VOID (int, count),
                );

START_TEST (resizable_array_without_count_casted_by_offset) {
  resizable_array_without_count_casted_by_offset_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .count = 2,
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_without_count_casted_by_offset_t, &orig, CMP_RPTR_COUNT);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_casted_by_string_t,
                (int8_t *, data, , , { "size" }, "size_field_name"),
                int size,
                );

START_TEST (resizable_array_casted_by_string) {
  resizable_array_casted_by_string_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .size = 2 * sizeof (orig.data[0]),
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_casted_by_string_t, &orig, CMP_RPTR_SIZE);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_without_size_casted_by_string_t,
                (int8_t *, data, , , { "size" }, "size_field_name"),
                VOID (int, size),
                );

START_TEST (resizable_array_without_size_casted_by_string) {
  resizable_array_without_size_casted_by_string_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .size = 2 * sizeof (orig.data[0]),
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_without_size_casted_by_string_t, &orig, CMP_RPTR_SIZE);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_without_count_casted_by_string_t,
                (int8_t *, data, , , { "count" }, "count_field_name"),
                VOID (int, count),
                );

START_TEST (resizable_array_without_count_casted_by_string) {
  resizable_array_without_count_casted_by_string_t orig =
    {
      .data = (__typeof__ (orig.data[0])[]){ -1, 1, },
      .count = 2,
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_without_count_casted_by_string_t, &orig, CMP_RPTR_COUNT);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_mr_ptr_t,
                (mr_ptr_t, data, , "dynamic_type"),
                int MR_SIZE,
                (char *, dynamic_type),
                );

START_TEST (resizable_mr_ptr) {
  resizable_mr_ptr_t orig =
    {
      .data = { (resizable_mr_ptr_t[]){ { { NULL }, 0, "mr_ptr_t", }, { { NULL }, 0, "string_t", }, } },
      .MR_SIZE = 2 * sizeof (resizable_mr_ptr_t),
      .dynamic_type = "resizable_mr_ptr_t",
    };
  ALL_METHODS (ASSERT_SAVE_LOAD, resizable_mr_ptr_t, &orig);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (int32_array3_t,
                (int32_t, n, [3]),
                (int32_t, tail),
                );

TYPEDEF_STRUCT (resizable_array_into_array_t,
                (int32_t *, data, , "elements of the array of q, saved before it", { "count" }, "count_field_name"),
                int count,
                (int32_array3_t *, q),
                );

START_TEST (resizable_array_into_array) {
  int32_array3_t array = { .n = { 1, 2, 3 }, .tail = 4 };
  int offset, count;
  for (offset = 0; offset < 3; ++offset)
    for (count = 1; offset + count <= 3; ++count)
      {
        resizable_array_into_array_t orig = { .data = &array.n[offset], .count = count, .q = &array };
        ALL_METHODS (ASSERT_SAVE_LOAD, resizable_array_into_array_t, &orig);
      }
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (int32_pair_t,
                (int32_t, a),
                (int32_t, b),
                );

TYPEDEF_STRUCT (field_pointer_into_struct_t,
                (int32_t *, p, , "a field of the struct of s, saved before it"),
                (int32_pair_t *, s),
                );

START_TEST (field_pointer_into_struct) {
  int32_pair_t pair = { 1, 2 };
  field_pointer_into_struct_t first = { .p = &pair.a, .s = &pair };
  ALL_METHODS (ASSERT_SAVE_LOAD, field_pointer_into_struct_t, &first);
  field_pointer_into_struct_t second = { .p = &pair.b, .s = &pair };
  ALL_METHODS (ASSERT_SAVE_LOAD, field_pointer_into_struct_t, &second);
} END_TEST

TYPEDEF_STRUCT (int32_pair_in_struct_t,
                (int32_pair_t, pair),
                (int32_t, tail),
                );

TYPEDEF_STRUCT (struct_pointer_into_struct_t,
                (int32_pair_t *, p, , "a struct field of the struct of s, saved before it"),
                (int32_pair_in_struct_t *, s),
                );

START_TEST (struct_pointer_into_struct) {
  int32_pair_in_struct_t outer = { .pair = { 1, 2 }, .tail = 3 };
  struct_pointer_into_struct_t orig = { .p = &outer.pair, .s = &outer };
  ALL_METHODS (ASSERT_SAVE_LOAD, struct_pointer_into_struct_t, &orig);
} END_TEST

  /********************************************************************************************************/

TYPEDEF_STRUCT (resizable_array_odd_size_into_array_t,
                (int32_t *, data, , "elements of the array of q, the size is not a multiple of the element size", { "size" }, "size_field_name"),
                int size,
                (int32_array3_t *, q),
                );

START_TEST (resizable_array_odd_size_into_array) {
  int32_array3_t array = { .n = { 1, 2, 3 }, .tail = 4 };
  resizable_array_odd_size_into_array_t orig = { .data = &array.n[1], .size = 2 * sizeof (array.n[0]) + 2, .q = &array };
  char * saved = MR_SAVE_CINIT (resizable_array_odd_size_into_array_t, &orig);
  ck_assert_msg (saved != NULL, "save failed");
  ck_assert_msg (strstr (saved, ".data = /* ref = ") != NULL, "pointer into the array is not saved as a reference:\n%s", saved);
  MR_FREE (saved);
} END_TEST

  /********************************************************************************************************/

/* the pointers are saved before the array; the second one extends the block of the first one past the end of the array */
TYPEDEF_STRUCT (extended_pointer_into_array_t,
                (int32_t *, first, , "pointer on one element of the array"),
                (int32_t *, data, , "elements of the array and the field after it", { "count" }, "count_field_name"),
                int count,
                (int32_array3_t *, q),
                );

START_TEST (resizable_array_extended_into_array) {
  int32_array3_t array = { .n = { 1, 2, 3 }, .tail = 4 };
  int offset;
  for (offset = 0; offset < 2; ++offset)
    {
      extended_pointer_into_array_t orig = { .first = &array.n[offset], .data = &array.n[offset], .count = 4 - offset, .q = &array };
      mr_ptrdes_t * ptrs = MR_SAVE (extended_pointer_into_array_t, &orig);
      ck_assert_msg (ptrs != NULL, "save failed");
      mr_idx_t i, child;
      for (i = 1; i < ptrs[0].next; ++i)
        if ((MR_TYPE_ARRAY == ptrs[i].mr_type) && ptrs[i].fdp && (0 == strcmp (ptrs[i].fdp->name.str, "n")))
          {
            int count = 0;
            for (child = ptrs[i].first_child; child != MR_NULL_IDX; child = ptrs[child].next)
              ++count;
            ck_assert_msg (count == sizeof (array.n) / sizeof (array.n[0]), "array of %d elements is saved with %d elements",
                           (int)(sizeof (array.n) / sizeof (array.n[0])), count);
          }
      MR_FREE (ptrs);
    }
} END_TEST

  /********************************************************************************************************/

MAIN_TEST_SUITE (
                 (resizable_array_size, "test pointer as a resizable array casted by name of size field as char[]"),
                 (resizable_array_count, "test pointer as a resizable array casted by name of count field as char[]"),
                 (resizable_array_size_as_bool, "test pointer as a resizable array with size typed as bool"),
                 (resizable_array_count_as_bool, "test pointer as a resizable array with count typed as bool"),
                 (resizable_array_size_as_int8, "test pointer as a resizable array with size typed as int8_t"),
                 (resizable_array_count_as_int8, "test pointer as a resizable array with count typed as int8_t"),
                 (resizable_array_size_as_int16, "test pointer as a resizable array with size typed as int16_t"),
                 (resizable_array_count_as_int16, "test pointer as a resizable array with count typed as int16_t"),
                 (resizable_array_size_as_int32, "test pointer as a resizable array with size typed as int32_t"),
                 (resizable_array_count_as_int32, "test pointer as a resizable array with count typed as int32_t"),
                 (resizable_array_size_as_int64, "test pointer as a resizable array with size typed as int64_t"),
                 (resizable_array_count_as_int64, "test pointer as a resizable array with count typed as int64_t"),
                 (resizable_array_size_as_bitfield, "test pointer as a resizable array with size typed as bitfield"),
                 (resizable_array_count_as_bitfield, "test pointer as a resizable array with count typed as bitfield"),
                 (resizable_array_size_as_enum, "test pointer as a resizable array with size typed as enum"),
                 (resizable_array_count_as_enum, "test pointer as a resizable array with count typed as enum"),
                 (resizable_array_size_as_int_ptr, "test pointer as a resizable array with size typed as pointer to int"),
                 (resizable_array_count_as_int_ptr, "test pointer as a resizable array with count typed as pointer to int"),
                 (resizable_array_without_size, "test pointer as a resizable array with non-serializable size casted by size as a string"),
                 (resizable_array_without_count, "test pointer as a resizable array with non-serializable count casted by size as a string"),
                 (resizable_array_size_casted_by_offset, "test pointer as a resizable array casted by offset of the size field"),
                 (resizable_array_count_casted_by_offset, "test pointer as a resizable array casted by offset of the count field"),
                 (resizable_array_without_size_casted_by_offset, "test pointer as a resizable array with non-serializable size casted by offset of the size field"),
                 (resizable_array_without_count_casted_by_offset, "test pointer as a resizable array with non-serializable count casted by offset of the size field"),
                 (resizable_array_casted_by_string, "test pointer as a resizable array casted by name of the size field as string"),
                 (resizable_array_casted_by_string, "test pointer as a resizable array casted by name of the count field as string"),
                 (resizable_array_without_size_casted_by_string, "test pointer as a resizable array with non-serializable size casted by name of the size field as string"),
                 (resizable_array_without_count_casted_by_string, "test pointer as a resizable array with non-serializable count casted by name of the size field as string"),
                 (resizable_mr_ptr, "test mr_ptr_t as a resizable array"),
                 (resizable_array_into_array, "test pointer as a resizable array into an array that is saved after it"),
                 (field_pointer_into_struct, "test pointer on a field of a struct that is saved after it"),
                 (struct_pointer_into_struct, "test pointer on the first struct field of a struct that is saved after it"),
                 (resizable_array_odd_size_into_array, "test pointer as a resizable array with a size that is not a multiple of the element size into an array"),
                 (resizable_array_extended_into_array, "test extended pointer into an array that is saved after it")
                 );
