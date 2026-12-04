#include <assert.h>
#include <metaresc.h>
#include <check.h>

#include <regression.h>

START_TEST (json_cross_ref) {
  char * mr_conf_json = MR_SAVE_JSON (mr_conf_t, &mr_conf);
  ck_assert_msg (mr_conf_json, "Memory allocation failed");

  mr_ra_load_ptrdes_t load_json = {};
  mr_add_ptr_to_list (&load_json.ptrs);
  ck_assert_msg (load_json.ptrs.ra, "Memory allocation failed");
  mr_json_load (mr_conf_json, &load_json);
  mr_idx_t ptrs_json_count = load_json.ptrs.size / sizeof (load_json.ptrs.ra[0]);

  mr_ptrdes_t * ptrs_orig = MR_SAVE (mr_conf_t, &mr_conf);
  ck_assert_msg (ptrs_orig, "Serialization to graph failed");
  mr_ptrdes_t * map[ptrs_orig->next] = {};
  mr_idx_t i, j;
  bool mismatched_nodes = false;

  for (i = 1; i < ptrs_orig->next; ++i)
    ptrs_orig[i].idx = 0;
  mr_remove_empty_nodes (ptrs_orig);
  for (i = 1; i < ptrs_orig->next; ++i)
    map[ptrs_orig[i].idx] = &ptrs_orig[i];

  ck_assert_msg (ptrs_json_count <= ptrs_orig->next, "Number of nodes of deserialized JSON is more then in the original structure");
  
  for (i = 1; i < ptrs_json_count; ++i)
    if (load_json.ptrs.ra[i].fdp)
      {
        ck_assert_msg (map[i], "Deserialized JSON has a node that is not presented in original structure");
        ck_assert_msg (map[i]->fdp, "Unnamed node in original structure has a name in deserialized JSON");

        if (strcmp (load_json.ptrs.ra[i].fdp->name.str, map[i]->fdp->name.str) != 0)
          {
            fprintf (stderr, "[%d] original struct field name '%s' mismatched JSON deserialized '%s'\n",
                     i,
                     map[i]->fdp ? map[i]->fdp->name.str : "unnamed",
                     load_json.ptrs.ra[i].fdp ? load_json.ptrs.ra[i].fdp->name.str : "unnamed");

            fprintf (stderr, "Path in the original struct: ");
            for (j = map[i]->parent; j != MR_NULL_IDX; j = ptrs_orig[j].parent)
              fprintf (stderr, "(%s : %s) ",
                       ptrs_orig[j].fdp ? ptrs_orig[j].fdp->stype.type : "untyped",
                       ptrs_orig[j].fdp ? ptrs_orig[j].fdp->name.str : "unnamed");
            fprintf (stderr, "\n");

            fprintf (stderr, "Path in deserialized JSON: ");
            for (j = load_json.ptrs.ra[i].parent; j != MR_NULL_IDX; j = load_json.ptrs.ra[j].parent)
              fprintf (stderr, "(%s : %s) ",
                       load_json.ptrs.ra[j].fdp ? load_json.ptrs.ra[j].fdp->stype.type : "untyped",
                       load_json.ptrs.ra[j].fdp ? load_json.ptrs.ra[j].fdp->name.str : "unnamed");
            fprintf (stderr, "\n");
            mismatched_nodes = true;
          }
      }

  mr_free_load_values (&load_json.ptrs);
  MR_FREE (mr_conf_json);
  MR_FREE (ptrs_orig);

  ck_assert_msg (!mismatched_nodes, "Deserialized JSON has mismatched nodes with original structure");
} END_TEST

MAIN_TEST_SUITE ((json_cross_ref, "validate that JSON deserialization node indexing matches original node indexing"));
