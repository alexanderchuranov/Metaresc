#include <metaresc.h>
#include <check.h>

#include <regression.h>

#define REFERENCE_SIZE (1 << 10)
#define REFERENCE_TYPE int32_t

mr_mem_t mr_mem;
static int mr_malloc_cnt = 0;
static int mr_realloc_cnt = 0;
static int mr_free_cnt = 0;

static void * _calloc (const char * filename, const char * function, int line, size_t count, size_t size)
{
  ++mr_malloc_cnt;
  return (mr_mem.calloc (filename, function, line, count, size));
}

static void * _realloc (const char * filename, const char * function, int line, void * ptr, size_t size)
{
  ++mr_realloc_cnt;
  return (mr_mem.realloc (filename, function, line, ptr, size));
}

static void _free (const char * filename, const char * function, int line, void * ptr)
{
  ++mr_free_cnt;
  mr_mem.free (filename, function, line, ptr);
}

static int
get_number_of_memory_ops (int n, void callback (mr_res_t * res))
{
  int i;
  mr_res_t res;
  REFERENCE_TYPE * array;
  
  res.type = MR_STRINGIFY_READONLY (REFERENCE_TYPE);
  res.MR_SIZE = n * sizeof (REFERENCE_TYPE);
  res.data.ptr = array = MR_CALLOC (n, sizeof (REFERENCE_TYPE));

  ck_assert_msg (array != NULL, "Failed to allocate reference array");

  for (i = 0; i < n; ++i)
    array[i] = i;

  mr_malloc_cnt = mr_realloc_cnt = mr_free_cnt = 0;
  callback (&res);
  int count = mr_malloc_cnt + mr_realloc_cnt + mr_free_cnt;

  MR_FREE (res.data.ptr);
  return (count);
}

static void
check_mem_ops_complexity (void callback (mr_res_t * res), char * method)
{ 
  mr_conf_init ();
  mr_mem = mr_conf.mr_mem;
  mr_conf.mr_mem.calloc = _calloc;
  mr_conf.mr_mem.realloc = _realloc;
  mr_conf.mr_mem.free = _free;
  
  int mem_ops_for_doubled_size =
    get_number_of_memory_ops (REFERENCE_SIZE << 1, callback) - get_number_of_memory_ops (REFERENCE_SIZE, callback);

  mr_conf.mr_mem = mr_mem;
  
  ck_assert_msg (mem_ops_for_doubled_size < 12,
                 "Number of memory operations (%d) grows higher than logarithmically for method %s",
                 mem_ops_for_doubled_size, method);
}

static void
mr_save_callback (mr_res_t * res)
{
  mr_ptrdes_t * ptrs = MR_SAVE (mr_res_t, res);
  if (ptrs)
    MR_FREE (ptrs);
}

START_TEST (mem_allocation_complexity_mr_save) {
  check_mem_ops_complexity (mr_save_callback, "MR_SAVE");
} END_TEST

#define CHECK_MEM_OPS_COMPLEXITY(METHOD, ...)				\
  static void MR_SAVE_ ## METHOD ## _CALLBACK (mr_res_t * res)		\
  {									\
    mr_rarray_t ra = MR_SAVE_ ## METHOD ## _RA (mr_res_t, res);		\
    if (ra.data.ptr)							\
      MR_FREE (ra.data.ptr);						\
  }									\
  START_TEST (mem_allocation_complexity_ ## METHOD) {			\
    check_mem_ops_complexity (MR_SAVE_ ## METHOD ## _CALLBACK, #METHOD); \
  } END_TEST

ALL_METHODS (CHECK_MEM_OPS_COMPLEXITY);

#define ITEMS_COUNT (100)

TYPEDEF_ENUM (alloc_color_t, ALLOC_RED, ALLOC_GREEN, ALLOC_BLUE);
TYPEDEF_UNION (alloc_num_t, (int32_t, i), (double, d));
TYPEDEF_STRUCT (alloc_item_t,
                (int32_t, id),
                (char *, name),
                (char, tag, [8]),
                (alloc_color_t, color),
                (long double, ld),
                (alloc_num_t, num, , "num_kind"),
                (int32_t, num_kind),
                );
TYPEDEF_STRUCT (alloc_root_t,
                (alloc_item_t *, items, , , { "items_count" }, "count_field_name"),
                (size_t, items_count),
                (alloc_item_t *, first),
                );

/*
  The most allocations that save and load of ITEMS_COUNT items may make. A load
  allocates the name of every item, and the rest are the items and the arrays of
  nodes and indexes, so a value of a document must not cost an allocation.
*/
#define SAVE_ALLOCATIONS_LIMIT_CINIT (33)
#define LOAD_ALLOCATIONS_LIMIT_CINIT (114)
#define SAVE_ALLOCATIONS_LIMIT_JSON (33)
#define LOAD_ALLOCATIONS_LIMIT_JSON (122)
#define SAVE_ALLOCATIONS_LIMIT_XML1 (31)
#define LOAD_ALLOCATIONS_LIMIT_XML1 (114)
#define SAVE_ALLOCATIONS_LIMIT_SCM (33)
#define LOAD_ALLOCATIONS_LIMIT_SCM (114)
#define SAVE_ALLOCATIONS_LIMIT_YAML (22)
#define LOAD_ALLOCATIONS_LIMIT_YAML (115)
#define SAVE_ALLOCATIONS_LIMIT_XML2 (25)
#define LOAD_ALLOCATIONS_LIMIT_XML2 (114)
#define SAVE_ALLOCATIONS_LIMIT_XDR (31)
#define LOAD_ALLOCATIONS_LIMIT_XDR (119)

static void
init_items (alloc_root_t * root)
{
  static alloc_item_t items[ITEMS_COUNT];
  static char names[ITEMS_COUNT][16];
  int i;
  for (i = 0; i < ITEMS_COUNT; ++i)
    {
      snprintf (names[i], sizeof (names[i]), "item%d", i);
      /* zeros at the end of the tag are escaped by some of the formats */
      items[i] = (alloc_item_t){ .id = i, .name = names[i], .tag = "tag", .color = ALLOC_BLUE, .ld = 1.5, .num.d = 2.5, .num_kind = 1, };
    }
  *root = (alloc_root_t){ .items = items, .items_count = ITEMS_COUNT, .first = &items[0], };
}

static void
start_allocations_count (void)
{
  mr_mem = mr_conf.mr_mem;
  mr_malloc_cnt = mr_realloc_cnt = 0;
  mr_conf.mr_mem.calloc = _calloc;
  mr_conf.mr_mem.realloc = _realloc;
}

static int
stop_allocations_count (void)
{
  mr_conf.mr_mem = mr_mem;
  return (mr_malloc_cnt + mr_realloc_cnt);
}

#define CHECK_ALLOCATIONS_COUNT(METHOD, ...)                            \
  START_TEST (allocations_count_ ## METHOD) {                           \
    alloc_root_t orig;                                                  \
    int pass;                                                           \
    init_items (&orig);                                                 \
    mr_conf_init ();                                                    \
    /* the first pass makes the allocations of a lazy initialization */ \
    for (pass = 0; pass < 2; ++pass)                                    \
      {                                                                 \
        alloc_root_t x;                                                 \
        start_allocations_count ();                                     \
        mr_rarray_t ra = MR_SAVE_ ## METHOD ## _RA (alloc_root_t, &orig); \
        int save_count = stop_allocations_count ();                     \
        ck_assert_msg (ra.data.ptr != NULL, "save failed for " #METHOD); \
        start_allocations_count ();                                     \
        mr_status_t status = MR_LOAD_ ## METHOD ## _RA (alloc_root_t, &ra, &x); \
        int load_count = stop_allocations_count ();                     \
        ck_assert_msg (MR_SUCCESS == status, "load failed for " #METHOD); \
        ck_assert_msg (0 == MR_CMP_STRUCTS (alloc_root_t, &orig, &x), "loaded values differ for " #METHOD); \
        if (pass > 0)                                                   \
          {                                                             \
            ck_assert_msg ((save_count > 0) && (save_count <= SAVE_ALLOCATIONS_LIMIT_ ## METHOD), \
                           "%d allocations in save of " #METHOD, save_count); \
            ck_assert_msg ((load_count > ITEMS_COUNT) && (load_count <= LOAD_ALLOCATIONS_LIMIT_ ## METHOD), \
                           "%d allocations in load of " #METHOD, load_count); \
          }                                                             \
        MR_FREE_RECURSIVELY (alloc_root_t, &x);                         \
        MR_FREE (ra.data.ptr);                                          \
      }                                                                 \
  } END_TEST

ALL_METHODS (CHECK_ALLOCATIONS_COUNT);

#define ALLOCATIONS_COUNT(METHOD) MR_IF_ELSE (MR_IS_EMPTY (METHOD)) ()  \
    ((allocations_count_ ## METHOD,                                     \
      "number of memory allocations of save and load of 100 items for " #METHOD),)

#define MEM_OPS_COMPLEXITY(METHOD) MR_IF_ELSE (MR_IS_EMPTY (METHOD)) ()	\
    ((mem_allocation_complexity_ ## METHOD,				\
      "test number of memory allocations for " #METHOD),)

MAIN_TEST_SUITE (
                 MR_FOREACH (MEM_OPS_COMPLEXITY, TEST_METHODS)
                 MR_FOREACH (ALLOCATIONS_COUNT, TEST_METHODS)
                 (mem_allocation_complexity_mr_save, "test number of memory allocations for MR_SAVE")
                 );
