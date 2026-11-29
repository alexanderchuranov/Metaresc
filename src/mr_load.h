#ifndef _MR_LOAD_H_
#define _MR_LOAD_H_

#include <metaresc.h>

/*
  Set of the nodes that have a reference index (ref_idx) in the document,
  keyed by that index. Its size depends on the number of the nodes, not on
  the values of the indexes. The hash is seeded at random, so a document can
  not choose indexes that fall into one bucket. It keeps a pointer on itself,
  so it must not be moved, and the nodes must not be reallocated while it is
  used. mr_ref_idx_set_find puts the searched index into the node MR_NULL_IDX
  for the time of the lookup.
*/
TYPEDEF_STRUCT (mr_ref_idx_set_t, ATTRIBUTES ( , "set of the nodes of a document keyed by their reference index"),
                (mr_ic_t, ic, , "set of the indexes of the nodes"),
                (mr_ptrdes_t *, ra, , "nodes of the document", { "count" }, "count_field_name"),
                (mr_idx_t, count, , "number of the nodes"),
                (uint64_t, seed, , "random odd multiplier of the hash"),
                );

extern mr_status_t mr_ref_idx_set_new (mr_ref_idx_set_t * set, mr_ra_ptrdes_t * ptrs);
extern mr_status_t mr_ref_idx_set_add (mr_ref_idx_set_t * set, mr_idx_t node);
extern mr_idx_t mr_ref_idx_set_find (mr_ref_idx_set_t * set, mr_idx_t ref_idx);
extern void mr_ref_idx_set_free (mr_ref_idx_set_t * set);

extern void mr_free_loaded_pointers (mr_ra_ptrdes_t *);
extern mr_status_t mr_set_crossref (mr_ra_ptrdes_t *, mr_idx_t, mr_idx_t);
extern mr_status_t mr_load_integer (mr_idx_t, mr_ra_ptrdes_t *);
extern mr_status_t mr_load_func (mr_idx_t, mr_ra_ptrdes_t *);
extern void mr_free_ptrdes_values (mr_ra_ptrdes_t *);
extern mr_status_t mr_validate_load (mr_ra_ptrdes_t *);

#endif /* _MR_LOAD_H_ */
