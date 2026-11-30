#include <check.h>
#include <metaresc.h>
#include <regression.h>

/*
  Save resolves void pointers by looking up their addresses among the saved
  nodes. The lookup must not reallocate the array of nodes, because the
  caller keeps a pointer on the node of the void pointer. The array is
  reallocated only when it is full, so the test saves graphs of different
  sizes. The failure shows up under AddressSanitizer as a use after free.
*/

TYPEDEF_STRUCT (void_ptr_lookup_t,
                (void *, unknown, , "points to an address that is not saved"),
                (int32_t *, array, , "changes the number of nodes", { "count" }, "count_field_name"),
                (int32_t, count, , "number of the elements of the array"),
                );

enum { MAX_COUNT = 256 };

START_TEST (save_void_ptr_to_unknown_address) {
  static int32_t array[MAX_COUNT];
  static char unknown;
  int count;

  for (count = 0; count <= MAX_COUNT; ++count)
    {
      void_ptr_lookup_t x = { .unknown = &unknown, .array = array, .count = count, };
      char * saved = MR_SAVE_CINIT (void_ptr_lookup_t, &x);
      ck_assert_msg (saved != NULL, "save of %d elements failed", count);

      void_ptr_lookup_t loaded;
      memset (&loaded, 0, sizeof (loaded));
      ck_assert_msg (MR_SUCCESS == MR_LOAD_CINIT (void_ptr_lookup_t, saved, &loaded), "load of %d elements failed", count);
      ck_assert_msg ((NULL == loaded.unknown) && (count == loaded.count), "loaded %d elements as %d", count, loaded.count);
      MR_FREE_RECURSIVELY (void_ptr_lookup_t, &loaded);
      MR_FREE (saved);
    }
} END_TEST

MAIN_TEST_SUITE ((save_void_ptr_to_unknown_address, "save of a void pointer to an address that is not saved"));
