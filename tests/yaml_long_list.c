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

  yaml_list_t loaded, * node;
  int i;
  memset (&loaded, 0, sizeof (loaded));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_YAML (yaml_list_t, saved, &loaded), "load of a list of %d nodes failed", COUNT);
  for (i = 0, node = &loaded; (i < COUNT) && (node != NULL); ++i, node = node->next)
    ck_assert_msg (i == node->value, "node %d has value %d", i, node->value);
  ck_assert_msg ((COUNT == i) && (NULL == node), "loaded list has a wrong length");

  MR_FREE_RECURSIVELY (yaml_list_t, &loaded);
  MR_FREE (saved);
  MR_FREE (nodes);
} END_TEST

MAIN_TEST_SUITE ((short_list_round_trip, "a list round-trips through YAML"),
                 (long_list_size, "a list of 5000 nodes is saved to YAML in linear size"));
