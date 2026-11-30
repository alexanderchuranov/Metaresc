#include <string.h>
#include <check.h>
#include <metaresc.h>
#include <regression.h>

/*
  Only a field void * MR_OPAQUE_DATA is opaque data. XDR writes its block of
  bytes as is, with the size from its size field; the other formats save it
  as NULL, as any void pointer. Save has no nodes for the content of a void
  pointer, so the indexes of the nodes after the block are the same on save
  and on XDR load. A field MR_OPAQUE_DATA of another type is an ordinary
  pointer for all formats.
*/

TYPEDEF_STRUCT (opaque_void_t,
                (int32_t *, before, , "points to size, which follows the opaque data"),
                (void *, MR_OPAQUE_DATA, , "opaque data", { "size" }, "size_field_name"),
                (int32_t, size, , "number of bytes of the opaque data"),
                (int32_t *, after, , "points to size too"),
                );

TYPEDEF_STRUCT (opaque_void_count_t,
                (int32_t *, before, , "points to size, which follows the opaque data"),
                (void *, MR_OPAQUE_DATA, , "opaque data", { "size" }, "count_field_name"),
                (int32_t, size, , "count of a void pointer is a number of bytes"),
                (int32_t *, after, , "points to size too"),
                );

TYPEDEF_STRUCT (opaque_typed_t,
                (int32_t *, before, , "points to count, which follows the array"),
                (int32_t *, MR_OPAQUE_DATA, , "an ordinary array, not opaque data", { "count" }, "count_field_name"),
                (int32_t, count, , "number of the elements of the array"),
                (int32_t *, inside, , "points into the array"),
                );

static uint8_t opaque_bytes[] = { 1, 2, 3, 4, 5, 6, };

#define ASSERT_OPAQUE_VOID(METHOD, TYPE, X) ({                          \
      mr_rarray_t saved = MR_SAVE_ ## METHOD ## _RA (TYPE, X);          \
      ck_assert_msg (saved.data.ptr != NULL, #METHOD " save failed");   \
      TYPE loaded;                                                      \
      memset (&loaded, 0, sizeof (loaded));                             \
      ck_assert_msg (MR_SUCCESS == MR_LOAD_ ## METHOD ## _RA (TYPE, &saved, &loaded), #METHOD " load failed"); \
      ck_assert_msg (loaded.before == &loaded.size, #METHOD " lost the reference before the opaque data"); \
      ck_assert_msg (loaded.after == &loaded.size, #METHOD " lost the reference after the opaque data"); \
      if (0 == strcmp (#METHOD, "XDR"))                                 \
        {                                                               \
          ck_assert_msg (loaded.size == sizeof (opaque_bytes), #METHOD " loaded size %d", (int)loaded.size); \
          ck_assert_msg ((loaded.MR_OPAQUE_DATA != NULL) &&             \
                         (0 == memcmp (loaded.MR_OPAQUE_DATA, opaque_bytes, sizeof (opaque_bytes))), \
                         #METHOD " lost the opaque data");              \
        }                                                               \
      else                                                              \
        ck_assert_msg (NULL == loaded.MR_OPAQUE_DATA, #METHOD " loaded content of a void pointer"); \
      MR_FREE (loaded.MR_OPAQUE_DATA);                                  \
      MR_FREE (saved.data.ptr);                                         \
    })

START_TEST (opaque_void_round_trip) {
  opaque_void_t x = { .MR_OPAQUE_DATA = opaque_bytes, .size = sizeof (opaque_bytes), };
  x.before = &x.size;
  x.after = &x.size;
  ALL_METHODS (ASSERT_OPAQUE_VOID, opaque_void_t, &x);
} END_TEST

START_TEST (opaque_void_count_round_trip) {
  opaque_void_count_t x = { .MR_OPAQUE_DATA = opaque_bytes, .size = sizeof (opaque_bytes), };
  x.before = &x.size;
  x.after = &x.size;
  ALL_METHODS (ASSERT_OPAQUE_VOID, opaque_void_count_t, &x);
} END_TEST

#define ASSERT_OPAQUE_TYPED(METHOD, X) ({                               \
      mr_rarray_t saved = MR_SAVE_ ## METHOD ## _RA (opaque_typed_t, X); \
      ck_assert_msg (saved.data.ptr != NULL, #METHOD " save failed");   \
      opaque_typed_t loaded;                                            \
      memset (&loaded, 0, sizeof (loaded));                             \
      ck_assert_msg (MR_SUCCESS == MR_LOAD_ ## METHOD ## _RA (opaque_typed_t, &saved, &loaded), #METHOD " load failed"); \
      ck_assert_msg ((5 == loaded.count) && (loaded.MR_OPAQUE_DATA != NULL), #METHOD " lost the array"); \
      int i;                                                            \
      for (i = 0; i < 5; ++i)                                           \
        ck_assert_msg (loaded.MR_OPAQUE_DATA[i] == 10 + i, #METHOD " loaded element %d as %d", i, loaded.MR_OPAQUE_DATA[i]); \
      ck_assert_msg (loaded.before == &loaded.count, #METHOD " lost the reference after the array"); \
      ck_assert_msg (loaded.inside == &loaded.MR_OPAQUE_DATA[2], #METHOD " lost the reference into the array"); \
      MR_FREE_RECURSIVELY (opaque_typed_t, &loaded);                    \
      MR_FREE (saved.data.ptr);                                         \
    })

START_TEST (opaque_typed_round_trip) {
  int32_t data[] = { 10, 11, 12, 13, 14 };
  opaque_typed_t x = { .MR_OPAQUE_DATA = data, .count = sizeof (data) / sizeof (data[0]), };
  x.before = &x.count;
  x.inside = &data[2];
  ALL_METHODS (ASSERT_OPAQUE_TYPED, &x);
} END_TEST

MAIN_TEST_SUITE ((opaque_void_round_trip, "XDR keeps void * opaque data as a block of bytes, references around it are kept"),
                 (opaque_void_count_round_trip, "a count field of void * opaque data is a number of bytes"),
                 (opaque_typed_round_trip, "a typed field MR_OPAQUE_DATA is saved as an ordinary array by all formats"));
