#include <time.h>

#include <metaresc.h>
#include <check.h>

#include <regression.h>

TYPEDEF_STRUCT (list_t,
                (mr_ptr_t, mr_ptr, , "ptr_type"),
                (list_t *, next));

TYPEDEF_STRUCT (typed_list_t,
                (char *, ptr_type),
                (list_t *, root));

TYPEDEF_STRUCT (vector_t,
                (vector_t *, vec),
                (size_t, vec_count));

static clock_t
union_resolution (int count, void (*save_load) (mr_res_t * res))
{
  int i;
  list_t * ra = MR_CALLOC (count, sizeof (ra[0]));
  ck_assert_msg (ra != NULL, "Memory allocation failed.");

  for (i = 1; i < count; ++i)
    {
      ra[i - 1].next = &ra[i];
      ra[i - 1].mr_ptr.ptr = "string";
    }
  ra[count - 1].next = &ra[0];

  typed_list_t typed_list = {
    .ptr_type = "string",
    .root = &ra[0],
  };

  mr_res_t res = {
    .type = "typed_list_t",
    .MR_SIZE = sizeof (typed_list_t),
    .data.ptr = &typed_list,
  };

  clock_t _start = clock ();
  save_load (&res);
  clock_t _finish = clock ();

  MR_FREE (ra);

  return (_finish - _start);
}

static clock_t
pointers_extension_overlap (int count, void (*save_load) (mr_res_t * res))
{
  int i;
  vector_t * ra = MR_CALLOC (count, sizeof (ra[0]));
  ck_assert_msg (ra != NULL, "Memory allocation failed.");

  for (i = 0; i < count; ++i)
    {
      ra[i].vec = &ra[i];
      ra[i].vec_count = 2;
    }
  ra[count - 1].vec_count = 1;

  mr_res_t res = {
    .type = "vector_t",
    .MR_SIZE = sizeof (vector_t),
    .data.ptr = &ra[0],
  };
  mr_type_void_fields ("mr_res_t", MR_STRINGIFY_READONLY (MR_SIZE));

  clock_t _start = clock ();
  save_load (&res);
  clock_t _finish = clock ();

  MR_FREE (ra);

  return (_finish - _start);
}

static clock_t
pointers_merger_overlap (int count, void (*save_load) (mr_res_t * res))
{
  int i;
  vector_t * ra = MR_CALLOC (count, sizeof (ra[0]));
  ck_assert_msg (ra != NULL, "Memory allocation failed.");

  for (i = 0; i < count; ++i)
    {
      ra[i].vec = &ra[count - 1 - i];
      ra[i].vec_count = 2;
    }
  ra[0].vec_count = 1;

  mr_res_t res = {
    .type = "vector_t",
    .MR_SIZE = sizeof (vector_t),
    .data.ptr = &ra[0],
  };
  mr_type_void_fields ("mr_res_t", MR_STRINGIFY_READONLY (MR_SIZE));

  clock_t _start = clock ();
  save_load (&res);
  clock_t _finish = clock ();

  MR_FREE (ra);

  return (_finish - _start);
}

static clock_t
min_test_run (int size, void (*save_load) (mr_res_t * res), clock_t (*test_run) (int count, void (*save_load) (mr_res_t * res)))
{
  int i;
  clock_t min_time = test_run (size, save_load);
  for (i = 0; i < 3; ++i)
    {
      clock_t another_try = test_run (size, save_load);
      min_time = MR_MIN (min_time, another_try);
    }
  return (min_time);
}

static void
check_cpu_complexity (void (*save_load) (mr_res_t * res), char * method,
                      clock_t (*test_run) (int count, void (*save_load) (mr_res_t * res)))
{
  int size = 1 << 8;
  clock_t base_time, double_time = min_test_run (size, save_load, test_run);

  do {
    size <<= 1;
    base_time = double_time;
    double_time = min_test_run (size, save_load, test_run);
  } while (double_time < CLOCKS_PER_SEC / 100);

  fprintf (stderr, "ratio = %f\n", (double)double_time / base_time);
  ck_assert_msg (double_time < 3 * base_time,
                 "performance issue for method '%s' %lu / %lu = %.02g",
                 method, (unsigned long)double_time, (unsigned long)base_time, (double)double_time / base_time);
}  

static void
mr_save_callback (mr_res_t * res)
{
  mr_ptrdes_t * ptrs = MR_SAVE (mr_res_t, res);
  ck_assert_msg (ptrs != NULL, "MR_SAVE failed");
  MR_FREE (ptrs);
}

START_TEST (union_resolution_complexity_mr_save) {
  check_cpu_complexity (mr_save_callback, "MR_SAVE", union_resolution);
} END_TEST

START_TEST (pointers_extension_overlap_complexity_mr_save) {
  check_cpu_complexity (mr_save_callback, "MR_SAVE", pointers_extension_overlap);
} END_TEST

START_TEST (pointers_merger_overlap_complexity_mr_save) {
  check_cpu_complexity (mr_save_callback, "MR_SAVE", pointers_merger_overlap);
} END_TEST

#ifdef HAVE_RPC_TYPES_H

TYPEDEF_STRUCT (nested_t,
                (nested_t *, kids, , , { "kids_count" }, "count_field_name"),
                (int, kids_count));

/*
  Loads a chain of arrays of the given depth, where the first element of every
  array has the next one. The blocks of the arrays move while they are loaded,
  and the time of the load must not grow with the depth for every element.
*/
static clock_t
nested_arrays_load (int depth, void (*save_load) (mr_res_t * res))
{
  enum { KIDS = 3, LOADS = 32 };
  nested_t root = {}, * node = &root;
  nested_t * ra = MR_CALLOC (depth, KIDS * sizeof (ra[0]));
  ck_assert_msg (ra != NULL, "Memory allocation failed.");

  int i;
  for (i = 0; i < depth; ++i)
    {
      node->kids = &ra[i * KIDS];
      node->kids_count = KIDS;
      node = &node->kids[0];
    }

  mr_rarray_t stream = MR_SAVE_XDR_RA (nested_t, &root);
  ck_assert_msg (stream.data.ptr != NULL, "MR_SAVE_XDR_RA failed");

  clock_t time = 0;
  for (i = 0; i < LOADS; ++i)
    {
      nested_t x = {};
      clock_t _start = clock ();
      mr_status_t status = MR_LOAD_XDR_RA (nested_t, &stream, &x);
      time += clock () - _start;
      ck_assert_msg (MR_SUCCESS == status, "MR_LOAD_XDR_RA failed");
      MR_FREE_RECURSIVELY (nested_t, &x);
    }

  MR_FREE (stream.data.ptr);
  MR_FREE (ra);

  return (time);
}

#endif /* HAVE_RPC_TYPES_H */

START_TEST (nested_arrays_load_complexity_xdr) {
#ifdef HAVE_RPC_TYPES_H
  check_cpu_complexity (NULL, "XDR", nested_arrays_load);
#endif /* HAVE_RPC_TYPES_H */
} END_TEST

#define CPU_COMPLEXITY(METHOD, ...)					\
  static void mr_save_ ## METHOD ## _callback (mr_res_t * res)		\
  {									\
    mr_rarray_t ra = MR_SAVE_ ## METHOD ## _RA (mr_res_t, res);		\
    ck_assert_msg (ra.data.ptr != NULL, "MR_SAVE_" #METHOD "_RA failed"); \
    mr_res_t _res = {};							\
    mr_status_t status = MR_LOAD_ ## METHOD ## _RA (mr_res_t, &ra, &_res); \
    ck_assert_msg (status == MR_SUCCESS, "MR_LOAD_" #METHOD "_RA failed"); \
    MR_FREE_RECURSIVELY (mr_res_t, &_res);				\
    MR_FREE (ra.data.ptr);						\
  }									\
  START_TEST (union_resolution_complexity_ ## METHOD) {			\
    check_cpu_complexity (mr_save_ ## METHOD ## _callback, #METHOD,	\
                          union_resolution);				\
  } END_TEST								\
  START_TEST (pointers_extension_overlap_complexity_ ## METHOD) {	\
    check_cpu_complexity (mr_save_ ## METHOD ## _callback, #METHOD,	\
			  pointers_extension_overlap);			\
  } END_TEST								\
  START_TEST (pointers_merger_overlap_complexity_ ## METHOD) {		\
    check_cpu_complexity (mr_save_ ## METHOD ## _callback, #METHOD,	\
			  pointers_merger_overlap);			\
  } END_TEST

#define SKIP_METHOD_XDR 0
#define SKIP_METHOD_XML2 0
#define SKIP_METHOD_YAML 0

ALL_METHODS (CPU_COMPLEXITY);

#define CPU_COMPLEXITY_TESTS(METHOD)					\
  MR_IF_ELSE (SKIP_METHOD_ ## METHOD)					\
    ((union_resolution_complexity_ ## METHOD, "test union resolution complexity for " #METHOD), \
     (pointers_extension_overlap_complexity_ ## METHOD, "test pointers extnsion complexity for " #METHOD), \
     (pointers_merger_overlap_complexity_ ## METHOD, "test pointers overlap resolution complexity for " #METHOD),) \
    ()

MAIN_TEST_SUITE (
                 MR_FOREACH (CPU_COMPLEXITY_TESTS, TEST_METHODS)
                 (nested_arrays_load_complexity_xdr, "test complexity of XDR load of nested arrays"),
                 (union_resolution_complexity_mr_save, "test union resolution complexity for MR_SAVE"),
                 (pointers_extension_overlap_complexity_mr_save, "test pointers extension overlap complexity for MR_SAVE"),
                 (pointers_merger_overlap_complexity_mr_save, "test pointers merger overlap complexity for MR_SAVE")
                 );
