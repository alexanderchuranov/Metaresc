#include <check.h>
#include <metaresc.h>
#include <regression.h>

/*
  Every node of a list is a level of nesting in XML. libxml2 loads at most a
  few hundred levels, but save must not overflow the stack.
*/

TYPEDEF_STRUCT (xml2_list_t, (int32_t, value), (xml2_list_t *, next));

static xml2_list_t *
make_list (int count)
{
  xml2_list_t * nodes = MR_CALLOC (count, sizeof (nodes[0]));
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
  xml2_list_t * nodes = make_list (100);
  ASSERT_SAVE_LOAD (XML2, xml2_list_t, nodes);
  MR_FREE (nodes);
} END_TEST

START_TEST (long_list_save) {
  enum { COUNT = 100000 };
  xml2_list_t * nodes = make_list (COUNT);
  char * saved = MR_SAVE_XML2 (xml2_list_t, nodes);
  ck_assert_msg (saved != NULL, "save of a list of %d nodes failed", COUNT);
  ck_assert_msg (strstr (saved, "<value>99999</value>") != NULL, "the last node is not saved");
  MR_FREE (saved);
  MR_FREE (nodes);
} END_TEST

MAIN_TEST_SUITE ((short_list_round_trip, "a list round-trips through XML2"),
                 (long_list_save, "a list of 100000 nodes is saved to XML2 without recursion"));
