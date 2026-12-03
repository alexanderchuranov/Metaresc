#include <check.h>
#include <metaresc.h>
#include <regression.h>

/*
  Every node of a list is a level of nesting in YAML, and libyaml indents
  every level of a block collection: the output grew with the square of the
  length of a list. Deep collections use the flow style.
*/

TYPEDEF_STRUCT (yaml_list_t, (int32_t, value), (yaml_list_t *, next));

static yaml_list_t *
make_list (int count)
{
  yaml_list_t * nodes = MR_CALLOC (count, sizeof (nodes[0]));
  int i;
  ck_assert_msg (nodes != NULL, "out of memory");
  for (i = 0; i < count; ++i)
    {
      nodes[i].value = i;
      nodes[i].next = (i + 1 < count) ? &nodes[i + 1] : NULL;
    }
  return (nodes);
}

START_TEST (short_list_round_trip) {
  yaml_list_t * nodes = make_list (100);
  ASSERT_SAVE_LOAD (YAML, yaml_list_t, nodes);
  MR_FREE (nodes);
} END_TEST

START_TEST (long_list_size) {
  enum { COUNT = 5000 };
  yaml_list_t * nodes = make_list (COUNT);
  char * saved = MR_SAVE_YAML (yaml_list_t, nodes);
  ck_assert_msg (saved != NULL, "save of a list of %d nodes failed", COUNT);
  /* about 20 bytes for a node, with indents it was 50 MB */
  ck_assert_msg (strlen (saved) < (1 << 20), "a list of %d nodes takes %zu bytes", COUNT, strlen (saved));
  /*
    The list is not loaded back: newer versions of libyaml reject documents
    nested deeper than 1000 levels, and every node adds two levels. The
    short list is deep enough to round-trip through the flow style.
  */
  MR_FREE (saved);
  MR_FREE (nodes);
} END_TEST

TYPEDEF_ENUM (yaml_color_t, YAML_RED, YAML_BLUE);
TYPEDEF_STRUCT (yaml_scalars_t,
                (int32_t, i),
                (double, d),
                (bool, b),
                (char, c),
                (yaml_color_t, color),
                (char, tag, [8]),
                (char *, str));

static long node_allocations = 0;
static void * (*saved_calloc) (const char *, const char *, int, size_t, size_t);

static void *
counting_calloc (const char * filename, const char * function, int line, size_t count, size_t size)
{
  /* scalar values are not copied while the nodes are built */
  if (0 == strcmp (function, "mr_strdup"))
    ++node_allocations;
  return (saved_calloc (filename, function, line, count, size));
}

START_TEST (scalars_are_not_copied) {
  yaml_scalars_t orig = { .i = -7, .d = 2.5, .b = true, .c = 'x', .color = YAML_BLUE, .tag = "tag", .str = "string" };
  char * saved = MR_SAVE_YAML (yaml_scalars_t, &orig);
  ck_assert_msg (saved != NULL, "save failed");

  yaml_scalars_t loaded;
  /* the first load initializes the library */
  ck_assert_msg (MR_SUCCESS == MR_LOAD_YAML (yaml_scalars_t, saved, &loaded), "load failed");
  MR_FREE_RECURSIVELY (yaml_scalars_t, &loaded);

  saved_calloc = mr_conf.mr_mem.calloc;
  mr_conf.mr_mem.calloc = counting_calloc;
  node_allocations = 0;
  mr_status_t status = MR_LOAD_YAML (yaml_scalars_t, saved, &loaded);
  mr_conf.mr_mem.calloc = saved_calloc;

  ck_assert_msg (MR_SUCCESS == status, "load failed");
  ck_assert_msg ((-7 == loaded.i) && (2.5 == loaded.d) && loaded.b && ('x' == loaded.c) && (YAML_BLUE == loaded.color)
                 && (0 == strcmp ("tag", loaded.tag)) && (NULL != loaded.str) && (0 == strcmp ("string", loaded.str)),
                 "loaded values differ");
  /* the only copy is the string of the loaded structure */
  ck_assert_msg (1 == node_allocations, "%ld copies of strings", node_allocations);
  MR_FREE_RECURSIVELY (yaml_scalars_t, &loaded);
  MR_FREE (saved);
} END_TEST

MAIN_TEST_SUITE ((short_list_round_trip, "a list round-trips through YAML"),
                 (long_list_size, "a list of 5000 nodes is saved to YAML in linear size"),
                 (scalars_are_not_copied, "load does not copy values of YAML scalars"));
