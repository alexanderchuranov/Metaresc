/* -*- C -*- */
/* I hate this bloody country. Smash. */
/* This file is a part of Metaresc project */

#include <metaresc.h>
#include <mr_ic.h>
#include <mr_stringify.h>
#include <mr_save.h>

TYPEDEF_FUNC (mr_idx_t, mr_save_handler_t, (mr_save_data_t *));

static mr_save_handler_t mr_save_handler[];

static mr_idx_t mr_save_inner (void * data, mr_fd_t * fdp, mr_idx_t count, mr_save_data_t * mr_save_data, mr_idx_t parent);

/**
 * Selects a union branch by its index in the declaration order. An index out
 * of range selects the first branch.
 * @param tdp type descriptor of the union
 * @param idx index of the branch
 * @return field descriptor of the branch or NULL for an empty union
 */
static inline mr_fd_t *
mr_union_discriminator_by_idx (mr_td_t * tdp, int idx)
{
  /* check that field index in union is valid and reset to default otherwise */
  if ((idx < 0) || (idx >= tdp->param.union_param.fields_count))
    idx = 0;
  if (tdp->param.union_param.fields_count > 0) /* check for an empty union */
    return (tdp->param.struct_param.fields[idx]);
  else
    return (NULL);
}

/**
 * Selects a union branch by name. An unknown or empty name selects the first
 * branch.
 * @param tdp type descriptor of the union
 * @param name name of the branch, may be NULL
 * @return field descriptor of the branch or NULL for an empty union
 */
static inline mr_fd_t *
mr_union_discriminator_by_name (mr_td_t * tdp, char * name)
{
  if (name != NULL)
    if (name[0])
      {
        mr_fd_t * fdp = mr_get_fd_by_name (tdp, name);
        if (NULL != fdp)
          return (fdp);
      }
  
  if (tdp->param.union_param.fields_count > 0) /* check for an empty union */
    return (tdp->param.union_param.fields[0]);
  else
    return (NULL);
}

/**
 * Selects a union branch by the name in a char array. As in C, a char array
 * may be filled up to its size without a terminating zero.
 * @param tdp type descriptor of the union
 * @param name char array with the name of the branch
 * @param size size of the char array, 0 for a zero terminated string of unknown size
 * @return field descriptor of the branch or NULL for an empty union
 */
static mr_fd_t *
mr_union_discriminator_by_char_array (mr_td_t * tdp, char * name, size_t size)
{
  if ((0 == size) || (memchr (name, 0, size) != NULL))
    return (mr_union_discriminator_by_name (tdp, name));

  /* size is the size of the char array type, so the copy is bounded by the type */
  char terminated[size + 1];
  memcpy (terminated, name, size);
  terminated[size] = 0;
  return (mr_union_discriminator_by_name (tdp, terminated));
}

/**
 * Looks up a union branch in the discriminator overrides of a field.
 * @param ud_overrides lookup table of overrides, may be NULL
 * @param value value of the discriminator
 * @return field descriptor of the branch or NULL if there is no override
 */
static inline mr_fd_t *
mr_ud_override_value (mr_ic_t * ud_overrides, mr_enum_value_t value)
{
  if (NULL == ud_overrides)
    return (NULL);
  
  uintptr_t key = (uintptr_t)&value - offsetof (mr_ud_override_t, value); /* (mr_ud_override_t[]){{ .value = value }}; */
  mr_ptr_t * result = mr_ic_find (ud_overrides, key);
  mr_ud_override_t * udo = result ? result->ptr : NULL;
  return (udo ? udo->fdp : NULL);
}

/**
 * Makes a field descriptor for the element of a pointer from the descriptor
 * of the pointer field and switches the field to it.
 * @param fdp pointer on the field descriptor, replaced with ptr_fdp
 * @param ptr_fdp storage for the descriptor of the element
 */
static void
mr_init_pointer_fd (mr_fd_t ** fdp, mr_fd_t * ptr_fdp)
{
  *ptr_fdp = **fdp;
  ptr_fdp->stype.mr_type = ptr_fdp->stype.mr_type_aux;
  ptr_fdp->stype.mr_type_aux = ptr_fdp->mr_type_base;
  ptr_fdp->stype.mr_type_class = MR_POINTER_TYPE_CLASS;
  ptr_fdp->stype.size = sizeof (void*);
  ptr_fdp->offset = 0;
  ptr_fdp->unnamed = true;
  *fdp = ptr_fdp;
}

/**
 * Selects a union branch from the value of a discriminator. Integers, bools
 * and enums select a branch by override or index, strings and char arrays
 * by name, structures by their first field, pointers by the pointed value.
 * @param tdp type descriptor of the union
 * @param parent_fdp field descriptor of the discriminator
 * @param discriminator pointer on the value of the discriminator
 * @param ud_overrides lookup table of discriminator overrides, may be NULL
 * @return field descriptor of the branch or NULL for an empty union
 */
static mr_fd_t *
mr_union_discriminator_by_type (mr_td_t * tdp, mr_fd_t * parent_fdp, void * discriminator, mr_ic_t * ud_overrides)
{
  mr_enum_value_t value = { 0 };
  mr_type_t mr_type = parent_fdp->stype.mr_type;
  /* size of a char array discriminator, 0 for a zero terminated string of unknown size */
  size_t size = parent_fdp->stype.size;
  mr_fd_t fd;

  for (;;)
    {
      switch (mr_type) /* switch over basic types */
        {
        case MR_TYPE_BOOL:
          {
            value._unsigned = !!*(bool*)discriminator;
            mr_fd_t * fdp = mr_ud_override_value (ud_overrides, value);
            if (fdp)
              return (fdp);
            return (mr_union_discriminator_by_idx (tdp, value._unsigned));
          }

#define CASE_RETURN_BY_TYPE(TYPE) CASE_RETURN_BY_TYPE_ (TYPE, MR_TYPE_DETECT (TYPE))
#define CASE_RETURN_BY_TYPE_(TYPE, MR_TYPE)                             \
          case MR_TYPE:                                                 \
            {                                                           \
              value._unsigned = *(TYPE*)discriminator;                  \
              mr_fd_t * fdp = mr_ud_override_value (ud_overrides, value); \
              if (fdp)                                                  \
                return (fdp);                                           \
              return (mr_union_discriminator_by_idx (tdp, value._unsigned)); \
            }

          MR_FOREACH (CASE_RETURN_BY_TYPE, uint8_t, int8_t, uint16_t, int16_t, uint32_t, int32_t, uint64_t, int64_t);
          CASE_RETURN_BY_TYPE_ (mr_uintmax_t, MR_TYPE_UINT128);
          CASE_RETURN_BY_TYPE_ (mr_intmax_t, MR_TYPE_INT128);

        case MR_TYPE_BITFIELD:
          {
            mr_uintmax_t bf_value = 0;
            mr_ptrdes_t ptrdes = { .data.ptr = discriminator, .fdp = parent_fdp, };
            mr_td_t * enum_tdp = parent_fdp->stype.tdp;

            mr_save_bitfield_value (&ptrdes, &bf_value); /* get value of the bitfield */

            value._unsigned = bf_value;
            mr_fd_t * fdp = mr_ud_override_value (ud_overrides, value);
            if (fdp)
              return (fdp);

            if (MR_TYPE_ENUM == parent_fdp->stype.mr_type_aux)
              {
                /* if bitfield is a enumeration then get named discriminator from enum value meta field */
                mr_ed_t * edp = mr_get_enum_by_value (enum_tdp, value);
                return (mr_union_discriminator_by_name (tdp, edp ? edp->meta : NULL));
              }

            if (MR_TYPE_BOOL == parent_fdp->stype.mr_type_aux)
              value._unsigned = !!value._unsigned;

            return (mr_union_discriminator_by_idx (tdp, value._unsigned));
          }

        case MR_TYPE_CHAR_ARRAY:
          return (mr_union_discriminator_by_char_array (tdp, (char*)discriminator, size));

        case MR_TYPE_STRING:
          return (mr_union_discriminator_by_name (tdp, *(char**)discriminator));

        case MR_TYPE_ENUM:
          {
            mr_td_t * enum_tdp = parent_fdp->stype.tdp;
            if (NULL == enum_tdp)
              return (mr_union_discriminator_by_name (tdp, NULL));

            value = mr_get_enum_value (enum_tdp, discriminator);
            mr_fd_t * fdp = mr_ud_override_value (ud_overrides, value);
            if (fdp)
              return (fdp);
            mr_ed_t * edp = mr_get_enum_by_value (enum_tdp, value); /* get named discriminator from enum value meta field */
            return (mr_union_discriminator_by_name (tdp, edp ? edp->meta : NULL));
          }

        case MR_TYPE_ARRAY:
          if (parent_fdp->stype.mr_type_aux != MR_TYPE_POINTER)
            {
              mr_type = parent_fdp->stype.mr_type_aux;
              size = parent_fdp->stype.size;
              int i;
              for (i = 0; i < parent_fdp->stype.dim.dim_count; ++i)
                if (parent_fdp->stype.dim.dim[i] > 0)
                  size /= parent_fdp->stype.dim.dim[i];
              break;
            }

          mr_init_pointer_fd (&parent_fdp, &fd);
          __attribute__ ((fallthrough));
          /* NB! proceed to pointer branch */
        case MR_TYPE_POINTER:
          /* if discriminator is a pointer then we need address of the content */
          discriminator = *(void**)discriminator;
          if (NULL == discriminator)
            return (mr_union_discriminator_by_name (tdp, NULL));
          mr_type = parent_fdp->stype.mr_type_aux;
          /* a char array type without a descriptor is a zero terminated string of unknown size */
          size = parent_fdp->stype.tdp ? parent_fdp->stype.tdp->size : 0;
          if (MR_TYPE_POINTER == mr_type)
            mr_init_pointer_fd (&parent_fdp, &fd);
          break;

        case MR_TYPE_VOID:
          mr_type = parent_fdp->stype.mr_type_aux;
#define NONRESOLVABLE (0 MR_FOREACH (MR_ONE_SHIFT, MR_TYPE_VOID, MR_TYPE_ARRAY, MR_TYPE_POINTER))
          if ((NONRESOLVABLE >> mr_type) & 1)
            mr_type = MR_TYPE_NONE;
          break;

        case MR_TYPE_STRUCT:
        case MR_TYPE_UNION:
        case MR_TYPE_ANON_UNION:
        case MR_TYPE_NAMED_ANON_UNION:
          if (parent_fdp->stype.tdp)
            if ((parent_fdp->stype.tdp->param.union_param.fields_count >= 1) &&
                parent_fdp->stype.tdp->is_union_discriminator)
              {
                discriminator = (char*)discriminator + parent_fdp->stype.tdp->param.union_param.fields[0]->offset;
                parent_fdp = parent_fdp->stype.tdp->param.union_param.fields[0];
                mr_type = parent_fdp->stype.mr_type;
                size = parent_fdp->stype.size;
                break;
              }
          __attribute__ ((fallthrough));
          /* NB! proceed to default branch */
        default:
          mr_type = MR_TYPE_NONE;
          break;
        }
      
      /* prevent from infinit redirect loop */
      if (MR_TYPE_NONE == mr_type)
        break;
    }
  
  return (mr_union_discriminator_by_name (tdp, NULL));
}

/**
 * Compares cached union discriminators by union field and discriminated
 * field.
 * @param x index of a union discriminator in mr_save_data->mr_ra_ud
 * @param y index of another union discriminator
 * @param context save context
 * @return comparation sign
 */
int
mr_uds_cmp (const mr_ptr_t x, const mr_ptr_t y, const void * context)
{
  const mr_save_data_t * mr_save_data = context;
  const mr_union_discriminator_t * x_ud = &mr_save_data->mr_ra_ud[x.uintptr];
  const mr_union_discriminator_t * y_ud = &mr_save_data->mr_ra_ud[y.uintptr];
  int diff = (x_ud->union_fdp > y_ud->union_fdp) - (x_ud->union_fdp < y_ud->union_fdp);
  if (diff)
    return (diff);
  return ((x_ud->discriminated_fdp > y_ud->discriminated_fdp) -
          (x_ud->discriminated_fdp < y_ud->discriminated_fdp));
}

/**
 * Hash function for the set of cached union discriminators of a node.
 * @param x index of a union discriminator in mr_save_data->mr_ra_ud
 * @param context save context
 * @return hash value of the union field and discriminated field
 */
mr_hash_value_t
mr_uds_get_hash (mr_ptr_t x, const void * context)
{
  const mr_save_data_t * mr_save_data = context;
  const mr_union_discriminator_t * x_ud = &mr_save_data->mr_ra_ud[x.uintptr];
  return ((uintptr_t)x_ud->union_fdp + (uintptr_t)x_ud->discriminated_fdp);
}

/**
 * Comparator for union discriminator info structures
 * @param x index in mr_union_discriminator_t rarray
 * @param y index in mr_union_discriminator_t rarray
 * @param content void pointer to context
 */
int
mr_ud_cmp (const mr_ptr_t x, const mr_ptr_t y, const void * context)
{
  const mr_save_data_t * mr_save_data = context;
  const mr_union_discriminator_t * x_ud = &mr_save_data->mr_ra_ud[x.uintptr];
  const mr_union_discriminator_t * y_ud = &mr_save_data->mr_ra_ud[y.uintptr];
  return ((x_ud->union_fdp > y_ud->union_fdp) - (x_ud->union_fdp < y_ud->union_fdp));
}

/**
 * Hash function for a lookup of a union discriminator by union field.
 * @param x index of a union discriminator in mr_save_data->mr_ra_ud
 * @param context save context
 * @return hash value of the union field
 */
mr_hash_value_t
mr_ud_get_hash (mr_ptr_t x, const void * context)
{
  const mr_save_data_t * mr_save_data = context;
  const mr_union_discriminator_t * x_ud = &mr_save_data->mr_ra_ud[x.uintptr];
  return ((uintptr_t)x_ud->union_fdp);
}

/**
 * Finds a union discriminator in the cache of a node. A node keeps a few
 * discriminators in a small set and switches to a hash table when the set is
 * full.
 * @param ptrdes node descriptor
 * @param key index of the discriminator to look for
 * @param mr_save_data save context
 * @return index of the found discriminator or -1
 */
static int
mr_ud_find (mr_ptrdes_t * ptrdes, mr_ptr_t key, mr_save_data_t * mr_save_data)
{
  switch (ptrdes->value_type)
    {
    case MR_VT_UD_PTR:
      {
        mr_ptr_t * find = mr_ic_find (ptrdes->union_discriminator, key);
        return (find ? find->uintptr : -1);
      }

    case MR_VT_UD_SET:
      {
        mr_ud_set_t * uds = &ptrdes->ud_set;
        int i;
        for (i = 0; i < uds->count; ++i)
          if (0 == mr_ud_cmp (key, (intptr_t)uds->idx[i], mr_save_data))
            return (uds->idx[i]);
        return (-1);
      }

    default:
      break;
    }

  return (-1);
}

/**
 * Adds a union discriminator to the cache of a node, unless an equal one is
 * already there. Converts the small set into a hash table when it is full.
 * @param ptrdes node descriptor
 * @param key index of the discriminator to add
 * @param mr_save_data save context
 * @return index of the added or found discriminator or -1 on error
 */
static int
mr_ud_add (mr_ptrdes_t * ptrdes, mr_ptr_t key, mr_save_data_t * mr_save_data)
{
  switch (ptrdes->value_type)
    {
    case MR_VT_UD_PTR:
      {
        mr_ptr_t * add = mr_ic_add (ptrdes->union_discriminator, key);
        return (add ? add->uintptr : -1);
      }

    case MR_VT_UD_SET:
      {
        int find = mr_ud_find (ptrdes, key, mr_save_data);
        if (find != -1)
          return (find);

        mr_ud_set_t * uds = &ptrdes->ud_set;
        if (uds->count > sizeof (uds->idx) / sizeof (uds->idx[0]))
          {
            MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNEXPECTED_NUMBER_OF_ITEMS, uds->count);
            uds->count = 0;
          }

        if (uds->count == sizeof (uds->idx) / sizeof (uds->idx[0]))
          {
            mr_ic_t * dst_ic = MR_CALLOC (1, sizeof (*dst_ic));
            if (NULL == dst_ic)
              {
                MR_MESSAGE (MR_LL_FATAL, MR_MESSAGE_OUT_OF_MEMORY);
                return (-1);
              }
            mr_res_t context = {
              .data = { mr_save_data },
              .type = "mr_save_data_t",
              .MR_SIZE = sizeof (mr_save_data_t),
            };
            mr_status_t status = mr_ic_hash_new (dst_ic, mr_ud_get_hash, mr_ud_cmp, "intptr", &context);
            if (MR_SUCCESS != status)
              {
                MR_FREE (dst_ic);
                return (-1);
              }

            int i;
            mr_ptr_t idx[sizeof (uds->idx) / sizeof (uds->idx[0])];

            for (i = 0; i < sizeof (idx) / sizeof (idx[0]); ++i)
              idx[i].uintptr = uds->idx[i];

            status = mr_ic_index (dst_ic, idx, sizeof (idx));
            if (MR_SUCCESS != status)
              {
                MR_FREE (dst_ic);
                return (-1);
              }

            ptrdes->union_discriminator = dst_ic;
            ptrdes->value_type = MR_VT_UD_PTR;

            mr_ptr_t * add = mr_ic_add (dst_ic, key);
            return (add ? add->uintptr : -1);
          }

        uds->idx[uds->count++] = key.uintptr;
        return (key.uintptr);
      }

    default:
      break;
    }
  return (-1);
}

/**
 * Calls a function for each union discriminator in the cache of a node.
 * @param ptrdes node descriptor
 * @param visit_fn function to call
 * @param context context for the function
 * @return status, failure if a call failed or the node has no cache
 */
static mr_status_t
mr_ud_foreach (mr_ptrdes_t * ptrdes, mr_visit_fn_t visit_fn, void * context)
{
  switch (ptrdes->value_type)
    {
    case MR_VT_UD_PTR:
      return (mr_ic_foreach (ptrdes->union_discriminator, visit_fn, context));

    case MR_VT_UD_SET:
      {
        mr_ud_set_t * uds = &ptrdes->ud_set;
        int i;
        for (i = 0; i < uds->count; ++i)
          if (MR_SUCCESS != visit_fn ((intptr_t)uds->idx[i], context))
            return (MR_FAILURE);
        return (MR_SUCCESS);
      }

    default:
      break;
    }
  return (MR_FAILURE);
}

/**
 * Frees the cache of union discriminators of a node.
 * @param ptrdes node descriptor
 */
void
mr_ud_free (mr_ptrdes_t * ptrdes)
{
  if (ptrdes->value_type == MR_VT_UD_PTR)
    {
      mr_ic_free (ptrdes->union_discriminator);
      MR_FREE (ptrdes->union_discriminator);
      ptrdes->union_discriminator = NULL;
    }
  ptrdes->value_type = MR_VT_VOID;
}

/**
 * Finds out union discriminator
 * @param mr_save_data save routines data and lookup structures
 * @param node index of the union node
 * @param union_fdp field descriptor with the name of the discriminator in meta
 * @return field descriptor of the discriminated branch
 */
mr_fd_t *
mr_union_discriminator (mr_save_data_t * mr_save_data, mr_idx_t node, mr_fd_t * union_fdp)
{
  mr_fd_t * fdp = NULL; /* marker that discriminator was not found */
  mr_idx_t parent, idx;
  intptr_t ud_idx, ud_find = -1;
  mr_union_discriminator_t * ud;
  char * discriminator = union_fdp->meta;
  mr_td_t * tdp = union_fdp->stype.tdp;

  if (NULL == tdp)
    return (NULL);

  /* if union meta field is a valid field name, then traverse thruogh parents and look for union discriminator */
  if (mr_get_any_fd_by_name (discriminator, NULL) == NULL)
    return (mr_union_discriminator_by_name (tdp, NULL));

  ud = mr_rarray_allocate_element ((void*)&mr_save_data->mr_ra_ud,
                                   &mr_save_data->mr_ra_ud_size, &mr_save_data->mr_ra_ud_alloc_size,
                                   sizeof (mr_save_data->mr_ra_ud[0]));
  /* create a record for further lookups in parent nodes for discriminator value */
  if (NULL == ud)
    return (NULL);

  memset (ud, 0, sizeof (*ud));
  /* this record is only for lookups and there is no guarantee that parents already have union resolution info */
  mr_save_data->mr_ra_ud_size -= sizeof (mr_save_data->mr_ra_ud[0]);
  ud_idx = mr_save_data->mr_ra_ud_size / sizeof (mr_save_data->mr_ra_ud[0]); /* index of lookup record */
  /* a shift by the width of MR_RA_UD_IDX_TYPE would be undefined if it is as wide as ud_idx */
  if ((MR_RA_UD_IDX_TYPE)ud_idx != ud_idx)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_TOO_MANY_UD, MR_STRINGIFY_READONLY (MR_RA_UD_IDX_TYPE));
      return (NULL);
    }
  ud->union_fdp = union_fdp; /* union field descriptor */

  /* traverse through parents up to root node */
  for (parent = node; parent != MR_NULL_IDX; parent = mr_save_data->ptrs.ra[parent].parent)
    {
      mr_ptrdes_t * parent_ptrdes = &mr_save_data->ptrs.ra[parent];
      /* checks if this parent already have union resolution info */
      ud_find = mr_ud_find (parent_ptrdes, ud_idx, mr_save_data);
      /* break the traverse loop if it has */
      if (ud_find != -1)
        break;

      if ((MR_TYPE_ARRAY == parent_ptrdes->mr_type) || (MR_TYPE_POINTER == parent_ptrdes->mr_type))
        continue;

      /* check if for some reason parent node doesn't have static field descriptor */
      if (NULL == parent_ptrdes->fdp)
        continue;
      /* check if for some reason parent node doesn't have cached type descriptor */
      if (NULL == parent_ptrdes->fdp->stype.tdp)
        continue;
      /* lookup for discriminator in this parent */
      mr_fd_t * parent_fdp = mr_get_fd_by_name (parent_ptrdes->fdp->stype.tdp, discriminator);
      if (NULL == parent_fdp)
        continue;
      
      /* get an address of discriminator field */
      void * discriminator_ptr = (char*)parent_ptrdes->data.ptr + parent_fdp->offset;
      fdp = mr_union_discriminator_by_type (tdp, parent_fdp, discriminator_ptr, &union_fdp->union_param);
      break;
    }

  if (-1 != ud_find)
    fdp = mr_save_data->mr_ra_ud[ud_find].discriminated_fdp; /* union discriminator info was found in some of the parents */
  else
    {
      /* if union is still not resolved, set it to default branch */
      if (NULL == fdp)
        fdp = mr_union_discriminator_by_name (tdp, NULL);

      /* form union discriminator resolution entity and deduplicate it with existing */
      ud->discriminated_fdp = fdp;
      mr_ptr_t * add = mr_ic_add (&mr_save_data->union_discriminators, ud_idx);
      if (NULL == add)
        return (NULL);
      if (add->uintptr == ud_idx)
        /* union discriminator info was not found in the set so we add new record */
        mr_save_data->mr_ra_ud_size += sizeof (mr_save_data->mr_ra_ud[0]);

      /* set 'parent' on one level up to include actual parent node into traversal below */
      if (parent != MR_NULL_IDX)
        parent = mr_save_data->ptrs.ra[parent].parent;
      ud_find = add->uintptr;
    }

  /* add union discriminator information to all parents which doesn't have it yet */
  for (idx = node; idx != parent; idx = mr_save_data->ptrs.ra[idx].parent)
    if (-1 == mr_ud_add (&mr_save_data->ptrs.ra[idx], ud_find, mr_save_data))
      return (NULL);

  return (fdp);
}

/**
 * Comparator for mr_ptrdes_t.
 * @param x value to compare
 * @param y value to compare
 * @return comparation sign
 */
static inline int
mr_cmp_ptrdes (mr_ptrdes_t * x, mr_ptrdes_t * y)
{
  int diff = ((x->data.uintptr > y->data.uintptr) - (x->data.uintptr < y->data.uintptr));
  if (diff)
    return (diff);
  
  diff = x->mr_type - y->mr_type;
  if (diff)
    return (diff);

  switch (x->mr_type)
    {
    case MR_TYPE_STRING:
    case MR_TYPE_CHAR_ARRAY:
    case MR_TYPE_CHAR:
    case MR_TYPE_NONE:
    case MR_TYPE_VOID:
    case MR_TYPE_BOOL:
    case MR_TYPE_INT8:
    case MR_TYPE_UINT8:
    case MR_TYPE_INT16:
    case MR_TYPE_UINT16:
    case MR_TYPE_INT32:
    case MR_TYPE_UINT32:
    case MR_TYPE_INT64:
    case MR_TYPE_UINT64:
    case MR_TYPE_INT128:
    case MR_TYPE_UINT128:
    case MR_TYPE_FLOAT:
    case MR_TYPE_COMPLEX_FLOAT:
    case MR_TYPE_DOUBLE:
    case MR_TYPE_COMPLEX_DOUBLE:
    case MR_TYPE_LONG_DOUBLE:
    case MR_TYPE_COMPLEX_LONG_DOUBLE:
    case MR_TYPE_FUNC_TYPE:
    case MR_TYPE_FUNC:
      break;
      
    case MR_TYPE_ARRAY:
    case MR_TYPE_BITFIELD:
      return ((x > y) - (x < y));
      
    case MR_TYPE_POINTER:
    case MR_TYPE_STRUCT:
    case MR_TYPE_ENUM:
    case MR_TYPE_UNION:
    case MR_TYPE_ANON_UNION:
    case MR_TYPE_NAMED_ANON_UNION:
      if ((NULL == x->fdp) || (NULL == y->fdp))
        return ((x->fdp > y->fdp) - (x->fdp < y->fdp));
      return ((x->fdp->stype.tdp > y->fdp->stype.tdp) - (x->fdp->stype.tdp < y->fdp->stype.tdp));
      
    case MR_TYPE_END_ANON_UNION:
    case MR_TYPE_LAST:
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNEXPECTED_MR_TYPE);
      break;
    }
  return (0);
}

#define MR_PTR_HASH_MASK (~3)

/**
 * Hash function for a lookup of saved nodes by address.
 * @param x index of a node
 * @param context array with node descriptors
 * @return hash value of the address of the node
 */
mr_hash_value_t
mr_typed_ptrdes_get_hash (const mr_ptr_t x, const void * context)
{
  const mr_ra_ptrdes_t * ra_ptrdes = context;
  return (ra_ptrdes->ra[x.uintptr].data.uintptr & MR_PTR_HASH_MASK);
}

/**
 * Compares saved nodes by address only.
 * @param x index of a node
 * @param y index of another node
 * @param context array with node descriptors
 * @return comparation sign
 */
int
mr_untyped_ptrdes_cmp (const mr_ptr_t x, const mr_ptr_t y, const void * context)
{
  const mr_ra_ptrdes_t * ra_ptrdes = context;
  uintptr_t x_ptr = ra_ptrdes->ra[x.uintptr].data.uintptr & MR_PTR_HASH_MASK;
  uintptr_t y_ptr = ra_ptrdes->ra[y.uintptr].data.uintptr & MR_PTR_HASH_MASK;
  return ((x_ptr > y_ptr) - (x_ptr < y_ptr));
}

TYPEDEF_STRUCT (mr_check_ud_ctx_t,
                (mr_save_data_t *, mr_save_data),
                (mr_idx_t, node),
                );
/**
 * We have a previously saved node that was a pointer,
 * but now we need to save the same pointer as a part of bigger structure. This means that
 * we need to relink content of the pointer to new place and set a reference on it.
 * Types of previously saved node matches with the type of node that we need to save.
 * Nevertheless there migth be child unions that were resolved dynamically in the context of
 * previously saved pointer. Context of new parent might be different and we need to double check
 * resolution of all unions. This function is a visitor to collection of union discriminators.
 * @return MR_SUCCESS if union discriminator resolves to the same branch of union, and MR_FAILURE otherwise
 */
static mr_status_t
mr_check_ud (mr_ptr_t key, void * context)
{
  mr_check_ud_ctx_t * mr_check_ud_ctx = context;
  mr_save_data_t * mr_save_data = mr_check_ud_ctx->mr_save_data;
  mr_ra_ptrdes_t * ptrs = &mr_save_data->ptrs;
  mr_idx_t idx = ptrs->size / sizeof (ptrs->ra[0]);
  mr_idx_t parent = ptrs->ra[idx].parent;
  mr_union_discriminator_t * ud = &mr_save_data->mr_ra_ud[key.uintptr];
  /* mr_ra_ud would be reallocaed within this function, so we need to get values from this node */
  mr_fd_t * discriminated_fdp = ud->discriminated_fdp;
  mr_fd_t * fdp = ptrs->ra[mr_check_ud_ctx->node].fdp;
  mr_td_t * tdp = fdp ? fdp->stype.tdp : NULL;

  /* here we check that union discriminator was resolved at the level of saved node.
     This means that resolution is not dependant on upper tree */
  if (NULL != tdp)
    if (NULL != mr_get_fd_by_name (tdp, ud->union_fdp->meta /* discriminator */))
      return (MR_SUCCESS);
  
  /* otherwise we need to find union resolution in the context of new parent */
  fdp = mr_union_discriminator (mr_save_data, parent, ud->union_fdp);

  return ((fdp == discriminated_fdp) ? MR_SUCCESS : MR_FAILURE);
}

/**
 * Checks whether a node is the first child of its parent.
 * @param ra array with node descriptors
 * @param node index of the node
 * @return true if the node is the first child
 */
static bool
is_first_child (mr_ptrdes_t * ra, mr_idx_t node)
{
  mr_idx_t parent = ra[node].parent;
  if (parent == MR_NULL_IDX)
    return (false);
  return (ra[parent].first_child == node);
}

/**
 * Checks whether a node is an ancestor of another node or the node itself.
 * @param ra array with node descriptors
 * @param node index of the descendant node
 * @param ref_idx index of the possible ancestor
 * @return true if ref_idx is node or one of its ancestors
 */
static bool
ref_is_parent (mr_ptrdes_t * ra, mr_idx_t node, mr_idx_t ref_idx)
{
  while ((node != MR_NULL_IDX) && (node != ref_idx))
    node = ra[node].parent;
  return (node == ref_idx);
}

/**
 * Returns a field descriptor of a node that stays valid after the save.
 * Non persistent (stack) descriptors are replaced with the descriptor of the
 * closest ancestor with a persistent one, or with the mr_ptr_fd of the type.
 * @param ra array with node descriptors
 * @param idx index of the node
 * @return field descriptor or NULL
 */
static mr_fd_t *
mr_get_persistent_fd (mr_ptrdes_t * ra, mr_idx_t idx)
{
  mr_fd_t * fdp = ra[idx].fdp;
  if (fdp->non_persistent) /* replace non persistent field descriptor on persistent */
    {
      mr_idx_t parent;
      for (parent = ra[idx].parent; parent != MR_NULL_IDX; parent = ra[parent].parent)
        if (ra[parent].fdp)
          if (!ra[parent].fdp->non_persistent)
            break;
      if (parent != MR_NULL_IDX)
        fdp = ra[parent].fdp;
      else
        fdp = fdp->stype.tdp ? &fdp->stype.tdp->mr_ptr_fd : NULL;
    }
  return (fdp);
}

/**
 * Moves the elements of an earlier saved pointer to the end of the children
 * of the parent of a node and marks the earlier pointer as a reference to
 * them. Used when a pointer being saved continues into memory that an
 * earlier pointer owns.
 * @param ptrs array with node descriptors
 * @param ref_parent index of the earlier saved pointer
 * @param idx index of the node being saved
 * @return number of moved nodes or 0 on error
 */
static mr_idx_t
move_nodes_to_parent (mr_ra_ptrdes_t * ptrs, mr_idx_t ref_parent, mr_idx_t idx)
{
  mr_ptrdes_t * ra = ptrs->ra;
  mr_idx_t ref_idx = ra[ref_parent].first_child;
  mr_idx_t parent = ra[idx].parent;
  mr_size_t element_size = mr_type_size (ra[idx].mr_type);
  if ((element_size == 0) && ra[idx].fdp && ra[idx].fdp->stype.tdp)
    element_size = ra[idx].fdp->stype.tdp->size;

  if (MR_NULL_IDX == parent)
    return (0);
  if (MR_NULL_IDX == ra[parent].first_child) /* the moved nodes are the first children of the parent */
    ra[parent].first_child = ref_idx;
  else
    {
      mr_idx_t last_child = mr_last_child_for_parent (ptrs, parent);
      if ((last_child == MR_NULL_IDX) || (ra[last_child].next != MR_NULL_IDX))
        return (0);
      ra[last_child].next = ref_idx;
    }

  ra[ref_parent].flags |= MR_IS_REFERENCE;
  ra[ref_idx].flags |= MR_IS_REFERENCED;

  mr_idx_t count = 0;
  mr_fd_t * fdp = mr_get_persistent_fd (ra, idx);
  for ( ; ref_idx != MR_NULL_IDX; ref_idx = ra[ref_idx].next)
    {
      ra[ref_idx].fdp = fdp;
      ra[ref_idx].flags &= ~MR_IS_UNNAMED;
      ra[ref_idx].flags |= ra[idx].flags & MR_IS_UNNAMED;

      ra[ref_idx].parent = parent;
      ptrs->last_child = ref_idx;
      ++count;
    }
  return (count);
}

/**
 * Finds the link that points on a node in the bucket of nodes with the same
 * address.
 * @param mr_save_data save context
 * @param idx index of the node
 * @return pointer on the link or NULL if the node is not found
 */
static mr_idx_t *
mr_get_idx_ptr (mr_save_data_t * mr_save_data, mr_idx_t idx)
{
  mr_idx_t * bucket = (mr_idx_t*)mr_ic_find (&mr_save_data->untyped_ptrs, (uintptr_t)idx);
  if (bucket == NULL)
    return (NULL);

  mr_ptrdes_t * ra = mr_save_data->ptrs.ra;
  for ( ; *bucket != MR_NULL_IDX; bucket = &ra[*bucket].idx)
    if (*bucket == idx)
      return (bucket);
  return (NULL);
}

/**
 * Finds a child of a node by address.
 * @param mr_save_data save context
 * @param parent index of the parent node
 * @param addr address of the child
 * @return index of the child or MR_NULL_IDX
 */
static mr_idx_t
mr_get_child_by_addr (mr_save_data_t * mr_save_data, mr_idx_t parent, uintptr_t addr)
{
  /*
    The node of NULL pointer is never in the index, so it serves as the lookup
    key with the address. mr_save restores the node on exit.
  */
  mr_save_data->ptrs.ra[MR_NULL_IDX].data.uintptr = addr;
  mr_idx_t * bucket = (mr_idx_t*)mr_ic_find (&mr_save_data->untyped_ptrs, (uintptr_t)MR_NULL_IDX);
  if (bucket == NULL)
    return (MR_NULL_IDX);

  mr_ptrdes_t * ra = mr_save_data->ptrs.ra;
  for ( ; *bucket != MR_NULL_IDX; bucket = &ra[*bucket].idx)
    if ((ra[*bucket].data.uintptr == addr) && (ra[*bucket].parent == parent))
      break;
  return (*bucket);
}

/**
 * Makes a non persistent field descriptor for the elements of a pointer.
 * @param mr_type type of the elements
 * @param fdp field descriptor of the pointer, may be NULL
 * @return field descriptor
 */
static mr_fd_t
mr_get_pointer_fd (mr_type_t mr_type, mr_fd_t * fdp)
{
  mr_fd_t fd = {};

  fd.stype.mr_type = mr_type;
  fd.stype.tdp = fdp ? fdp->stype.tdp : NULL;
  fd.stype.mr_type_aux = fdp ? fdp->mr_type_base : MR_TYPE_VOID;

  fd.non_persistent = true;
  fd.unnamed = true;
  fd.stype.size = mr_type_size (mr_type);
  if (fd.stype.size == 0)
    fd.stype.size = fd.stype.tdp ? fd.stype.tdp->size : 0;
  return (fd);
}

/*
  This function returns address of .next or .first_child field that refers on node idx.
  It assumes that ptrs.ra arena has at least one pre-allocated element.
  It also assumes that node [idx] has type MR_TYPE_POINTER.
  Both assumptions are not validated within this function.
  In default case we just need to walk list of children and find the one that refers on target node.
  This might yeld O(n) complexity for nodes within arrays of resizable pointers. For those cases we could
  find previous node based on it's address. Address could be calculated from address of node [idx].
  @param mr_save_data save context
  @param idx index of the node
  @return pointer on the link that refers on the node or NULL if not found
*/
static mr_idx_t *
find_prev_idx (mr_save_data_t * mr_save_data, mr_idx_t idx)
{
  mr_ptrdes_t * ra = mr_save_data->ptrs.ra;
  mr_idx_t parent = ra[idx].parent;
  mr_idx_t * idx_ptr = &ra[parent].first_child;

  if (*idx_ptr == idx)
    return (idx_ptr);

  switch (ra[parent].mr_type)
    {
    case MR_TYPE_POINTER:
    case MR_TYPE_ARRAY:
      {
        mr_idx_t prev = mr_get_child_by_addr (mr_save_data, parent, ra[idx].data.uintptr - sizeof (void*));
        if ((prev != MR_NULL_IDX) && (ra[prev].next == idx))
          return (&ra[prev].next);
      }
      __attribute__ ((fallthrough));

    default:
      for (idx_ptr = &ra[parent].first_child; *idx_ptr != MR_NULL_IDX; idx_ptr = &ra[*idx_ptr].next)
        if (*idx_ptr == idx)
          return (idx_ptr);
      break;
    }
  return (NULL);
}

/**
 * Merges the elements of an earlier saved pointer into the pointer that is
 * being saved. The parent of the node being saved and the earlier pointer
 * swap places in the graph, so fewer nodes need a new parent.
 * @param mr_save_data save context
 * @param ref_parent index of the earlier saved pointer
 * @param idx index of the node being saved
 * @param element_size size of an element
 * @return number of added nodes or 0 on error
 */
static mr_idx_t
merge_pointers_content (mr_save_data_t * mr_save_data, mr_idx_t ref_parent, mr_idx_t idx, mr_size_t element_size)
{
  /*
    Here we need to merge content of two pointers. Entire content of ref_parent needs to be appended to parent of idx.
    Affect of this function should be semantically the same as of move_nodes_to_parent, but amount of ref_parent content
    is greater than the other pointer and we need to swap parent and ref_parent in the graph, so update of 'parent' field
    will be required for less number of nodes.

    Below is a diagram of initial state:

                                        ┌────────────────┐                                                                  
                                        │ref_grand_parent│                                                                  
                                        └────────┬───────┘                                                                  
                                                 │                                                                          
┌────────────────┐                      ┌────────▼───────┐      ┌───────────────┐   ┌──────────┐  ┌───────────────┐         
│  grand_parent  │                      │ref_parent_first├─► ──►│ref_parent_prev├───►ref_parent├──►ref_parent_next│         
└────────┬───────┘                      └────────────────┘      └───────────────┘   └────┬─────┘  └───────────────┘         
         │                                                                               │                                  
┌────────▼───────┐      ┌───────────────┐   ┌──────────┐  ┌─────────────┐           ┌────▼─────┐  ┌────────┐      ┌────────┐
│  parent_first  ├─► ──►│  parent_prev  ├───►  parent  ├──► parent_next │           │    ref   ├──►ref_next├─►  ──►ref_last│
└────────────────┘      └───────────────┘   └────┬─────┘  └─────────────┘           └──────────┘  └────────┘      └────────┘
                                                 │                                                                          
                                            ┌────▼──────┐   ┌────┐      ┌──────────┐  ┌──────┐                              
                                            │first_child├───►next├──► ──►last_child├──► idx  │                              
                                            └───────────┘   └────┘      └──────────┘  └──────┘                              
                                                                                                                            
    Here is transformation that needs to be done:                                                                                                                                                                                                                     
                                        ┌────────────────┐                                                                  
                                        │ref_grand_parent│                                                                  
                                        └────────┬───────┘                                                                  
                                                 │                                                                          
┌────────────────┐                      ┌────────▼───────┐      ┌───────────────┐   ┌──────────┐  ┌───────────────┐         
│  grand_parent  │                      │ref_parent_first├─► ──►│ref_parent_prev├───►  PARENT  ├──►ref_parent_next│         
└────────┬───────┘                      └────────────────┘      └───────────────┘   └────┬─────┘  └───────────────┘         
         │                                                                               │                                  
┌────────▼───────┐      ┌───────────────┐   ┌──────────┐  ┌─────────────┐                │                                  
│  parent_first  ├─► ──►│  parent_prev  ├───►REF_PARENT├──► parent_next │                │                                  
└────────────────┘      └───────────────┘   └────┬─────┘  └─────────────┘                │                                  
                                                 │                                       │                                  
                                            ┌────▼──────┐   ┌────┐      ┌──────────┐  ┌──▼─────┐  ┌────────┐      ┌────────┐
                                            │first_child├───►next├──► ──►last_child├──► ref    ├──►ref_next├─►  ──►ref_last│
                                            └───────────┘   └────┘      └──────────┘  └────────┘  └────────┘      └────────┘
                                            
    Nodes PARENT and REF_PARENT needs to be swapped and the following references updated:
    1. ref_parent_prev.next = PARENT
    2. parent_prev.next = REF_PARENT
    3. last_child.next = ref
    4. All nodes from [first_child, next, ..., last_child] needs update to parent to REF_PARENT
    Search index over nodes (mr_save_data.untyped_ptrs) for PARENT and REF_PARENT also needs to be updated.
  */

  mr_idx_t parent = mr_save_data->ptrs.ra[idx].parent;
  mr_idx_t * parent_idx = mr_get_idx_ptr (mr_save_data, parent);
  mr_idx_t * ref_parent_idx = mr_get_idx_ptr (mr_save_data, ref_parent);
  mr_ptrdes_t * ra = mr_save_data->ptrs.ra;
  mr_ptrdes_t parent_ptrdes = ra[parent];
  mr_ptrdes_t ref_parent_ptrdes = ra[ref_parent];
  mr_idx_t * parent_prev = find_prev_idx (mr_save_data, parent);
  mr_idx_t * ref_parent_prev = find_prev_idx (mr_save_data, ref_parent);

  /* Update search index for both nodes */
  if (parent_idx)
    *parent_idx = ref_parent;
  if (ref_parent_idx)
    *ref_parent_idx = parent;

  /* Swap content */
  ra[ref_parent] = parent_ptrdes;
  ra[parent] = ref_parent_ptrdes;
  ra[parent].flags |= MR_IS_REFERENCE;

  /*
    we need to handle corner case when parent and ref_parent were linked as .next to each other
    Otherwise just update references on moved nodes.
  */
  if (parent_ptrdes.next == ref_parent)
    ra[ref_parent].next = parent;
  else if (ref_parent_prev)
    *ref_parent_prev = parent;

  if (ref_parent_ptrdes.next == parent)
    ra[parent].next = ref_parent;
  else if (parent_prev)
    *parent_prev = ref_parent;

  /* Go through the list of children and update parent */
  mr_idx_t * node;
  for (node = &parent_ptrdes.first_child; *node != MR_NULL_IDX; node = &ra[*node].next)
    ra[*node].parent = ref_parent;

  /* link children nodes of original ref_parent to the end of the list of original parent */
  *node = ref_parent_ptrdes.first_child;
  ra[ref_parent_ptrdes.first_child].flags |= MR_IS_REFERENCED;

  /* update last_child for furher appends */
  mr_save_data->ptrs.last_child = mr_get_child_by_addr (mr_save_data, idx, *(uintptr_t*)ref_parent_ptrdes.data.ptr + ref_parent_ptrdes.MR_SIZE - element_size);
  mr_save_data->pointer_idx = ref_parent;

  /* signal how many nodes were added */
  return (ref_parent_ptrdes.MR_SIZE / element_size);
}

/**
 * Saves the elements of a pointer into internal representation, or links
 * the pointer to already saved data.
 * @param mr_save_data save routines data and lookup structures
 * @param idx node index of the pointer
 * @return number of added nodes, zero on failure
 */
static mr_idx_t
mr_save_pointer_content (mr_save_data_t * mr_save_data, mr_idx_t idx)
{
  mr_ptrdes_t * ra = mr_save_data->ptrs.ra;
  mr_fd_t fd = mr_get_pointer_fd (ra[idx].mr_type_aux, ra[idx].fdp);
  if (fd.stype.size == 0)
    return (0);

  if (ra[idx].first_child != MR_NULL_IDX)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNEXPECTED_CHILDREN_NODES);
      return (0);
    }

  mr_idx_t i = 0;
  mr_idx_t count = ra[idx].MR_SIZE / fd.stype.size;
  char ** data = ra[idx].data.ptr;
  mr_save_data->pointer_idx = idx;
  while (i < count)
    {
      mr_idx_t nodes_added = mr_save_inner (*data + i * fd.stype.size, &fd, count - i, mr_save_data, mr_save_data->pointer_idx);
      if (nodes_added == 0)
        return (0);
      i += nodes_added;
    }

  return (i);
}

/**
 * Saves more elements of an earlier saved pointer, when a pointer saved later
 * refers into it and goes beyond its end.
 * @param mr_save_data save context
 * @param idx index of the earlier saved pointer
 * @param delta number of bytes to add
 * @return total number of elements of the pointer or 0 on error
 */
static mr_idx_t
mr_extend_pointer (mr_save_data_t * mr_save_data, mr_idx_t idx, mr_size_t delta)
{
  mr_ptrdes_t * ra = mr_save_data->ptrs.ra;
  mr_fd_t fd = mr_get_pointer_fd (ra[idx].mr_type_aux, ra[idx].fdp);
  if (fd.stype.size == 0)
    return (0);

  mr_idx_t first_child = ra[idx].first_child;
  if (first_child == MR_NULL_IDX)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNEXPECTED_CHILDREN_NODES);
      return (0);
    }

  mr_idx_t i = ra[idx].MR_SIZE / fd.stype.size;
  ra[idx].MR_SIZE += delta;
  mr_idx_t count = ra[idx].MR_SIZE / fd.stype.size;
  char ** data = ra[idx].data.ptr;

  mr_save_data->ptrs.last_child = mr_get_child_by_addr (mr_save_data, idx, ra[first_child].data.uintptr + (i - 1) * fd.stype.size);
  if ((mr_save_data->ptrs.last_child == MR_NULL_IDX) ||
      (mr_save_data->ptrs.ra[mr_save_data->ptrs.last_child].next != MR_NULL_IDX))
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNEXPECTED_CHILDREN_NODES);
      return (0);
    }

  mr_save_data->pointer_idx = idx;
  while (i < count)
    {
      mr_idx_t nodes_added = mr_save_inner (*data + i * fd.stype.size, &fd, count - i, mr_save_data, mr_save_data->pointer_idx);
      if (nodes_added == 0)
        return (0);
      i += nodes_added;
    }

  return (i);
}

/**
 * Resolves an element of a pointer that is being saved against a matching
 * node saved earlier. The pointer becomes a reference if the earlier block is
 * long enough, the earlier pointer is extended if it is shorter, and two
 * pointers are merged when they overlap in the middle.
 * @param mr_save_data save context, the node being saved is the spare node at the end
 * @param ref_idx index of the matching node saved earlier
 * @param resolved set to true if the pointer was resolved
 * @return number of elements of the pointer handled, 0 if not resolved or on error
 */
static mr_idx_t
resolve_pointer (mr_save_data_t * mr_save_data, mr_idx_t ref_idx, bool * resolved)
{
  mr_ra_ptrdes_t * ptrs = &mr_save_data->ptrs;
  mr_ptrdes_t * ra = ptrs->ra;
  mr_idx_t idx = ptrs->size / sizeof (ptrs->ra[0]);
  mr_idx_t parent = ra[idx].parent;
  mr_idx_t ref_parent = ra[ref_idx].parent;
  mr_size_t element_size = mr_type_size (ra[idx].mr_type);
  if ((element_size == 0) && ra[idx].fdp && ra[idx].fdp->stype.tdp)
    element_size = ra[idx].fdp->stype.tdp->size;
  if (element_size == 0)
    return (0);
  
  mr_size_t ref_mr_size = ra[ref_idx].MR_SIZE;
  if (ref_parent != MR_NULL_IDX)
    if ((ra[ref_parent].mr_type == MR_TYPE_POINTER) || (ra[ref_parent].mr_type == MR_TYPE_ARRAY))
      {
        mr_idx_t ref_first_child = ra[ref_parent].first_child;
        if (ref_first_child != MR_NULL_IDX)
          ref_mr_size = ra[ref_parent].MR_SIZE - (ra[ref_idx].data.ptr - ra[ref_first_child].data.ptr);
      }

  if (MR_NULL_IDX == ra[parent].first_child) /* this is the first element in resizable array */
    {
      if (ref_mr_size >= ra[idx].MR_SIZE)
        {
          *resolved = true;
          /* new resizable pointer is a part of already saved */
          ra[parent].first_child = ref_idx;
          ra[parent].flags |= MR_IS_REFERENCE;
          ra[ref_idx].flags |= MR_IS_REFERENCED;
          return (ra[idx].MR_SIZE / element_size);
        }
      /* otherwise we can handle only match with another resizable pointer */
      if (MR_TYPE_POINTER == ra[ref_parent].mr_type)
        {
          /*
            Currently saving resizable pointer is pointing into the middle of previously saved resizable pointer,
            but previously saved pointer is shorter then we need for new one.
            We need to append required number of nodes to previously saved pointer and set new resizable pointer as a references.
          */
          ra[parent].first_child = ref_idx;
          ra[parent].flags |= MR_IS_REFERENCE;
          ra[ref_idx].flags |= MR_IS_REFERENCED;
          *resolved = true;
          /* Need to save number of total nodes for current pointer, because this slot on arena will be reused for extension of another pointer */
          mr_idx_t total_nodes = ra[idx].MR_SIZE / element_size;
          mr_idx_t nodes_added = mr_extend_pointer (mr_save_data, ref_parent, ra[idx].MR_SIZE - ref_mr_size);
          return ((nodes_added == 0) ? 0 : total_nodes);
        }
    }
  else
    {
      /* we can handle only match with another resizable pointer */
      if ((MR_TYPE_POINTER == ra[ref_parent].mr_type) &&
          is_first_child (ra, ref_idx) &&
          !ref_is_parent (ra, parent, ref_parent))
        {
          /*
            in the middle of saving of resizable pointer we matched another resizable pointer
            we need to append all nodes from found resizable pointer to new one and
            adjust counters if total length of sequence increased
          */
          *resolved = true;
          mr_size_t parent_saved_size = ra[parent].MR_SIZE - ra[idx].MR_SIZE;
          if (ref_mr_size > ra[idx].MR_SIZE)
            ra[parent].MR_SIZE += ref_mr_size - ra[idx].MR_SIZE; /* increase size of resizable array on detected delta */

          /* based on size of pointers decide on aggregation method */
          if (parent_saved_size >= ref_mr_size)
            return (move_nodes_to_parent (ptrs, ref_parent, idx));
          else
            return (merge_pointers_content (mr_save_data, ref_parent, idx, element_size));
        }
    }
  
  return (0);
}

/**
 * Resolves a node that is being saved against earlier saved nodes with the same
 * address. Nodes of another type or with other union discriminators are
 * skipped. Strings and pointers become references, other nodes are moved
 * under the parent of the new node.
 * @param mr_save_data save context, the node being saved is the spare node at the end
 * @param ref_idx index of the first node with the same address
 * @param resolved set to true if the node was resolved
 * @return number of handled elements, 0 if not resolved or on error
 */
static mr_idx_t
resolve_matched (mr_save_data_t * mr_save_data, mr_idx_t ref_idx, bool * resolved)
{
  mr_ra_ptrdes_t * ptrs = &mr_save_data->ptrs;
  mr_ptrdes_t * ra = ptrs->ra;
  mr_idx_t idx = ptrs->size / sizeof (ptrs->ra[0]);
  mr_idx_t parent = ra[idx].parent;
  mr_check_ud_ctx_t mr_check_ud_ctx = { .mr_save_data = mr_save_data, };

  for ( ; ref_idx != MR_NULL_IDX; ref_idx = ra[ref_idx].idx)
    {
      mr_idx_t ref_parent = ra[ref_idx].parent;

      if (mr_cmp_ptrdes (&ra[ref_idx], &ra[idx]) != 0) /* skip pointers that typed differently */
        continue;

      /*
        Char arrays of different sizes are different types and are saved as separate copies.
        Content of a string saved earlier is moved into a char array that it fits into.
        MR_SIZE of a saved char array is its size, the new node has its size in the field descriptor.
        Content of a new string becomes a reference and reads on in the same memory.
      */
      if ((MR_TYPE_CHAR_ARRAY == ra[idx].mr_type) && (MR_TYPE_STRING != ra[parent].mr_type))
        {
          bool string_content = (ref_parent != MR_NULL_IDX) && (MR_TYPE_STRING == ra[ref_parent].mr_type);
          if (string_content ? (ra[ref_idx].MR_SIZE > ra[idx].fdp->stype.size) : (ra[ref_idx].MR_SIZE != ra[idx].fdp->stype.size))
            continue;
        }

      mr_check_ud_ctx.node = ref_idx;
      mr_status_t status = mr_ud_foreach (&ra[ref_idx], mr_check_ud, &mr_check_ud_ctx);

      if (MR_SUCCESS == status)
        switch (ra[parent].mr_type)
          {
          case MR_TYPE_STRING:
            *resolved = true;
            ra[parent].first_child = ref_idx;
            ra[parent].flags |= MR_IS_REFERENCE;
            ra[ref_idx].flags |= MR_IS_REFERENCED;
            return (1);

          case MR_TYPE_POINTER:
            {
              mr_idx_t nodes_added = resolve_pointer (mr_save_data, ref_idx, resolved);
              if (*resolved)
                return (nodes_added);
              break;
            }

          default:
            if (ref_parent != MR_NULL_IDX)
              {
                /*
                  The size of the elements of the pointer from ref_idx: the whole elements of its block.
                  MR_SIZE of ref_idx is not updated when the pointer is extended or merged with another one,
                  and a char array has the size of one element. A size field of a pointer may count bytes
                  that are not a whole element.
                */
                mr_size_t ref_size = ra[ref_idx].MR_SIZE;
                if (MR_TYPE_POINTER == ra[ref_parent].mr_type)
                  {
                    mr_size_t element_size = mr_get_pointer_fd (ra[ref_parent].mr_type_aux, ra[ref_parent].fdp).stype.size;
                    if (element_size != 0)
                      ref_size = ra[ref_parent].MR_SIZE / element_size * element_size;
                  }

                if (((MR_TYPE_STRING == ra[ref_parent].mr_type)
                     || ((MR_TYPE_POINTER == ra[ref_parent].mr_type)
                         && is_first_child (ra, ref_idx)
                         && (ra[idx].MR_SIZE >= ref_size)))
                    && !ref_is_parent (ra, parent, ref_parent))
                  {
                    *resolved = true;
                    if (MR_TYPE_CHAR_ARRAY == ra[idx].mr_type) /* content of a string takes the size of the char array */
                      ra[ref_idx].MR_SIZE = ra[idx].fdp->stype.size;
                    return (move_nodes_to_parent (ptrs, ref_parent, idx));
                  }
              }
            break;
          }
    }
  *resolved = false;
  return (0);
}

/**
 * Copies an integer value between nodes of different integer types. Pointers
 * are dereferenced. Used to set size fields from loaded data.
 * @param dst destination node
 * @param src source node
 */
void
mr_assign_int (mr_ptrdes_t * dst, mr_ptrdes_t * src)
{
  mr_uintmax_t value = 0;
  mr_type_t mr_type;
  void * src_data = src->data.ptr;
  void * dst_data = dst->data.ptr;

  if (MR_TYPE_POINTER == src->mr_type)
    src_data = *(void**)src_data;

  if (NULL == src_data)
    return;
  
  if (MR_TYPE_POINTER == dst->mr_type)
    dst_data = *(void**)dst_data;

  if (NULL == dst_data)
    return;
  
  if ((MR_TYPE_VOID == src->mr_type) || (MR_TYPE_POINTER == src->mr_type))
    mr_type = src->mr_type_aux;
  else
    mr_type = src->mr_type;

  switch (mr_type)
    {
    case MR_TYPE_VOID:
    case MR_TYPE_ENUM:
      {
        mr_td_t * tdp = src->fdp ? src->fdp->stype.tdp : NULL;
        if (NULL == tdp)
          break;
        if (tdp->mr_type != MR_TYPE_ENUM)
          break;

        switch (tdp->param.enum_param.mr_type_effective)
          {
#define GET_VALUE_BY_TYPE(TYPE) GET_VALUE_BY_TYPE_ (TYPE, MR_TYPE_DETECT (TYPE))
#define GET_VALUE_BY_TYPE_(TYPE, MR_TYPE) case MR_TYPE: value = *(TYPE*)src_data; break;
            MR_FOREACH (GET_VALUE_BY_TYPE, uint8_t, int8_t, uint16_t, int16_t, uint32_t, int32_t, uint64_t, int64_t);
#ifdef HAVE_INT128
            MR_FOREACH (GET_VALUE_BY_TYPE, mr_uint128_t, mr_int128_t);
#endif /* HAVE_INT128 */
          default:
            break;
          }
        break;
      }
      
      MR_FOREACH (GET_VALUE_BY_TYPE, bool, char, uint8_t, int8_t, uint16_t, int16_t, uint32_t, int32_t, uint64_t, int64_t);
      GET_VALUE_BY_TYPE_ (mr_uintmax_t, MR_TYPE_UINT128);
      GET_VALUE_BY_TYPE_ (mr_intmax_t, MR_TYPE_INT128);

    case MR_TYPE_BITFIELD:
      mr_save_bitfield_value (src, &value); /* get value of the bitfield */
      break;
    default:
      break;
    }

  if ((MR_TYPE_VOID == dst->mr_type) || (MR_TYPE_POINTER == dst->mr_type))
    mr_type = dst->mr_type_aux;
  else
    mr_type = dst->mr_type;

  switch (mr_type)
    {
    case MR_TYPE_VOID:
    case MR_TYPE_ENUM:
      {
        mr_td_t * tdp = dst->fdp ? dst->fdp->stype.tdp : NULL;
        if (NULL == tdp)
          break;
        if (tdp->mr_type != MR_TYPE_ENUM)
          break;

        switch (tdp->param.enum_param.mr_type_effective)
          {
#define SET_VALUE_BY_TYPE(TYPE) SET_VALUE_BY_TYPE_ (TYPE, MR_TYPE_DETECT (TYPE))
#define SET_VALUE_BY_TYPE_(TYPE, MR_TYPE) case MR_TYPE: *(TYPE*)dst_data = value; break;
            MR_FOREACH (SET_VALUE_BY_TYPE, uint8_t, int8_t, uint16_t, int16_t, uint32_t, int32_t, uint64_t, int64_t);
#ifdef HAVE_INT128
            MR_FOREACH (SET_VALUE_BY_TYPE, mr_uint128_t, mr_int128_t);
#endif /* HAVE_INT128 */
          default:
            break;
          }
        break;
      }

      MR_FOREACH (SET_VALUE_BY_TYPE, bool, char, uint8_t, int8_t, uint16_t, int16_t, uint32_t, int32_t, uint64_t, int64_t);
      SET_VALUE_BY_TYPE_ (mr_uintmax_t, MR_TYPE_UINT128);
      SET_VALUE_BY_TYPE_ (mr_intmax_t, MR_TYPE_INT128);

    case MR_TYPE_BITFIELD:
      mr_load_bitfield_value (dst, &value); /* set value of the bitfield */
      break;
    default:
      break;
    }
}

/**
 * Finds a field of a structure by offset with a binary search. Among fields
 * with the same offset (zero size fields) the last one is returned.
 * @param tdp type descriptor of the structure
 * @param offset offset of the field
 * @return field descriptor or NULL if no field has this offset
 */
static mr_fd_t *
mr_get_fd_by_offset (mr_td_t * tdp, __typeof__ (((mr_fd_t*)0)->offset) offset)
{
  unsigned idx;
  uintptr_t key = (uintptr_t)&offset - offsetof (mr_fd_t, offset); /* (mr_fd_t[]){{ .offset = offset }}; */
  mr_ic_rarray_t ic_rarray = {
    .ra = (mr_ptr_t*)tdp->param.struct_param.fields,
    .size = tdp->param.struct_param.fields_count * sizeof (tdp->param.struct_param.fields[0]),
  };
  int diff = mr_ic_sorted_array_find_idx (key, &ic_rarray, mr_fd_offset_cmp, NULL, &idx);
  /* do binary search first */
  if (diff)
    return (NULL);
  /*
    There might be zero size fields declared before designated field with specific offset.
    We need to skip them and find last relevant field in the ordered array.
    Iterate to the last field with the requested offset.
  */
  while ((idx + 1 < tdp->param.struct_param.fields_count) && (tdp->param.struct_param.fields[idx + 1]->offset == offset))
    ++idx;
  return (tdp->param.struct_param.fields[idx]);
}

/**
 * Builds a node descriptor of the size field of a pointer or array. The size
 * field is named or located by offset in the resource of the field and is
 * searched in the closest enclosing structure.
 * @param ptrdes receives the descriptor of the size field, zeroed if there is none
 * @param idx index of the pointer or array node
 * @param ptrs array with node descriptors
 */
void
mr_pointer_get_size_ptrdes (mr_ptrdes_t * ptrdes, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  memset (ptrdes, 0, sizeof (*ptrdes));

  mr_fd_t * fdp = ptrs->ra[idx].fdp;
  if ((NULL == fdp) || (NULL == fdp->res_type))
    return;

  bool field_by_name = ((0 == strcmp ("size_field_name", fdp->res_type)) || (0 == strcmp ("count_field_name", fdp->res_type)));
  bool field_by_offset = ((0 == strcmp ("size_field_offset", fdp->res_type)) || (0 == strcmp ("count_field_offset", fdp->res_type)));

  if (!field_by_name && !field_by_offset)
    return;
  if (field_by_name && (NULL == fdp->res.string))
    return;

  mr_idx_t parent;
  /* traverse through parents up to first structure */
  for (parent = ptrs->ra[idx].parent; parent != MR_NULL_IDX; parent = ptrs->ra[parent].parent)
    if (MR_TYPE_STRUCT == ptrs->ra[parent].mr_type)
      break;
  
  /* quit if parent structure was not found */    
  if (MR_NULL_IDX == parent)
    return;

  mr_td_t * parent_tdp = ptrs->ra[parent].fdp ? ptrs->ra[parent].fdp->stype.tdp : NULL;
  /* quit if structure type descriptor is missing */
  if (NULL == parent_tdp)
    return;

  mr_fd_t * parent_fdp = NULL;
  /* lookup for a size field in this parent */
  if (field_by_offset)
    parent_fdp = mr_get_fd_by_offset (parent_tdp, fdp->res.offset);
  if (field_by_name)
    parent_fdp = mr_get_fd_by_name (parent_tdp, fdp->res.string);
  /* quit if size field was not found in parent structure */
  if (NULL == parent_fdp)
    return;

  ptrdes->fdp = parent_fdp;
  ptrdes->mr_type = parent_fdp->stype.mr_type;
  ptrdes->mr_type_aux = parent_fdp->stype.mr_type_aux;
  ptrdes->data.ptr = (char*)ptrs->ra[parent].data.ptr + parent_fdp->offset; /* get an address of size field */
  ptrdes->vt_string = fdp->res_type;
  ptrdes->value_type = MR_VT_STRING;
}

/**
 * Save scheduler. Save any object into internal representation.
 * @param data a pointer on data
 * @param fdp a pointer on field descriptor
 * @param count number of elements of the same type that start at data
 * @param mr_save_data save routines data and lookup structures
 * @param parent index of parent node
 * @return number of added nodes, zero on failure
 */
static mr_idx_t
mr_save_inner (void * data, mr_fd_t * fdp, mr_idx_t count, mr_save_data_t * mr_save_data, mr_idx_t parent)
{
  mr_idx_t idx = mr_add_ptr_to_list (&mr_save_data->ptrs); /* add pointer on saving structure to list ptrs */
  if (MR_NULL_IDX == idx)
    return (0); /* memory allocation error occured */
  mr_ptrdes_t * ptrdes = &mr_save_data->ptrs.ra[idx];

  ptrdes->data.ptr = data;
  ptrdes->fdp = fdp;
  ptrdes->mr_type = fdp->stype.mr_type;
  ptrdes->mr_type_aux = fdp->stype.mr_type_aux;
  ptrdes->flags = fdp->unnamed ? MR_IS_UNNAMED : MR_NO_FLAGS;
  ptrdes->MR_SIZE = fdp->stype.size * count;
  ptrdes->parent = parent;
  ptrdes->first_child = MR_NULL_IDX;
  ptrdes->next = MR_NULL_IDX;
  ptrdes->idx = MR_NULL_IDX;
  ptrdes->value_type = MR_VT_UD_SET;
  ptrdes->ud_set.count = 0;

  /* forward reference resolving */
  mr_ptr_t * search_result = mr_ic_add (&mr_save_data->untyped_ptrs, (uintptr_t)idx);
  if (NULL == search_result)
    return (0);
  if (search_result->uintptr != idx)
    {
      mr_save_data->ptrs.size -= sizeof (mr_save_data->ptrs.ra[0]);
      bool resolved = false;
      mr_idx_t nodes_matched = resolve_matched (mr_save_data, search_result->uintptr, &resolved);
      if (resolved)
        return (nodes_matched);

      mr_save_data->ptrs.size += sizeof (mr_save_data->ptrs.ra[0]);

      mr_save_data->ptrs.ra[idx].idx = search_result->uintptr;
      search_result->uintptr = idx;
    }

  mr_add_child (&mr_save_data->ptrs, parent, idx);

  /*
    Resolution of the nodes saved later needs the size of the rest of the elements only from the first
    element of a pointer, and takes it from the pointer. A char array keeps the size of one element:
    its elements may be saved in several runs or moved from another pointer.
  */
  if (MR_TYPE_CHAR_ARRAY == fdp->stype.mr_type)
    mr_save_data->ptrs.ra[idx].MR_SIZE = fdp->stype.size;

  /* route saving handler */
  mr_save_handler_t save_handler = NULL;
  if ((fdp->stype.mr_type >= 0) && (fdp->stype.mr_type < MR_TYPE_LAST))
    save_handler = mr_save_handler[fdp->stype.mr_type];

  mr_idx_t nodes_added = 1;
  if (save_handler)
    nodes_added = save_handler (mr_save_data);

  mr_save_data->ptrs.ra[idx].fdp = mr_get_persistent_fd (mr_save_data->ptrs.ra, idx);

  return (nodes_added);
}

/**
 * MR_TYPE_FUNC & MR_TYPE_FUNC_TYPE type saving handler. Detects NULL pointers.
 * @param mr_save_data save routines data and lookup structures
 */
static mr_idx_t
mr_save_func (mr_save_data_t * mr_save_data)
{
  mr_idx_t idx = mr_save_data->ptrs.size / sizeof (mr_save_data->ptrs.ra[0]) - 1;
  if (NULL == *(void**)mr_save_data->ptrs.ra[idx].data.ptr)
    mr_save_data->ptrs.ra[idx].flags |= MR_IS_NULL;
  return (1);
}

/**
 * MR_STRING type saving handler. Saves string as internal representation tree node.
 * Detects if string content was already saved.
 * @param mr_save_data save routines data and lookup structures
 */
static mr_idx_t
mr_save_string (mr_save_data_t * mr_save_data)
{
  mr_idx_t idx = mr_save_data->ptrs.size / sizeof (mr_save_data->ptrs.ra[0]) - 1;
  char * str = *(char**)mr_save_data->ptrs.ra[idx].data.ptr;
  if (NULL == str)
    {
      mr_save_data->ptrs.ra[idx].flags |= MR_IS_NULL;
      return (1);
    }
  mr_fd_t fd = *mr_save_data->ptrs.ra[idx].fdp;
  fd.non_persistent = true;
  fd.stype.mr_type = MR_TYPE_CHAR_ARRAY;
  fd.stype.size = strlen (str) + 1;
  fd.stype.type = "char";
  return (mr_save_inner (str, &fd, 1, mr_save_data, idx));
}

/**
 * MR_TYPE_ENUM saving handler. Set mr_type_aux to mr_type from type descriptor.
 * @param mr_save_data save routines data and lookup structures
 */
static mr_idx_t
mr_save_enum (mr_save_data_t * mr_save_data)
{
  mr_idx_t idx = mr_save_data->ptrs.size / sizeof (mr_save_data->ptrs.ra[0]) - 1;
  mr_ptrdes_t * ptrdes = &mr_save_data->ptrs.ra[idx];
  mr_td_t * tdp = ptrdes->fdp->stype.tdp;

#define MR_INT_TYPES (0 MR_FOREACH (MR_ONE_SHIFT, MR_TYPE_UINT8, MR_TYPE_INT8, MR_TYPE_UINT16, MR_TYPE_INT16, MR_TYPE_UINT32, MR_TYPE_INT32, MR_TYPE_UINT64, MR_TYPE_INT64, MR_TYPE_UINT128, MR_TYPE_INT128))
  if (!((MR_INT_TYPES >> ptrdes->mr_type_aux) & 1))
    ptrdes->mr_type_aux = tdp ? tdp->param.enum_param.mr_type_effective : MR_TYPE_UINT8;
  return (1);
}

/**
 * MR_STRUCT type saving handler. Saves structure as internal representation tree node.
 * @param mr_save_data save routines data and lookup structures
 */
static mr_idx_t
mr_save_struct (mr_save_data_t * mr_save_data)
{
  mr_idx_t idx = mr_save_data->ptrs.size / sizeof (mr_save_data->ptrs.ra[0]) - 1;
  mr_td_t * tdp = mr_save_data->ptrs.ra[idx].fdp->stype.tdp;
  char * data = mr_save_data->ptrs.ra[idx].data.ptr;
  mr_idx_t i;
  for (i = 0; i < tdp->param.struct_param.fields_count; ++i)
    {
      mr_fd_t * fdp = tdp->param.struct_param.fields[i];
      mr_idx_t nodes_added = mr_save_inner (&data[fdp->offset], fdp, 1, mr_save_data, idx);
      if (nodes_added == 0)
        return (0);
    }
  return (1);
}

/**
 * MR_UNION type saving handler. Saves the branch that the discriminator selects.
 * @param mr_save_data save routines data and lookup structures
 */
static mr_idx_t
mr_save_union (mr_save_data_t * mr_save_data)
{
  mr_idx_t parent, idx = mr_save_data->ptrs.size / sizeof (mr_save_data->ptrs.ra[0]) - 1;
  mr_td_t * union_tdp = mr_save_data->ptrs.ra[idx].fdp->stype.tdp;
  char * data = mr_save_data->ptrs.ra[idx].data.ptr;

  for (parent = idx; parent != MR_NULL_IDX; parent = mr_save_data->ptrs.ra[parent].parent)
    if (mr_save_data->ptrs.ra[parent].fdp)
      if (!mr_save_data->ptrs.ra[parent].fdp->non_persistent)
        break;
      
  mr_fd_t * discriminated_fdp = NULL;
  if (parent != MR_NULL_IDX)
    discriminated_fdp = mr_union_discriminator (mr_save_data, idx, mr_save_data->ptrs.ra[parent].fdp);
  else if (union_tdp != NULL)
    discriminated_fdp = mr_union_discriminator_by_idx (union_tdp, 0);

  if (NULL != discriminated_fdp)
    return (mr_save_inner (&data[discriminated_fdp->offset], discriminated_fdp, 1, mr_save_data, idx));
  return (1);
}

/**
 * MR_ARRAY type saving handler. Saves array into internal representation.
 * @param mr_save_data save routines data and lookup structures
 */
static mr_idx_t
mr_save_array (mr_save_data_t * mr_save_data)
{
  mr_idx_t idx = mr_save_data->ptrs.size / sizeof (mr_save_data->ptrs.ra[0]) - 1;
  char * data = mr_save_data->ptrs.ra[idx].data.ptr;
  mr_fd_t fd = *mr_save_data->ptrs.ra[idx].fdp;
  mr_idx_t i, count = fd.stype.dim.dim[0];

  if (0 == count)
    return (1);
  if (0 == fd.stype.size)
    return (0);

  fd.non_persistent = true;
  fd.unnamed = true;
  fd.offset = 0;
  fd.stype.size /= count;

  if (fd.stype.dim.dim_count == 1)
    {
      fd.stype.mr_type = fd.stype.mr_type_aux;
      fd.stype.mr_type_aux = fd.mr_type_base;
      if (!mr_save_data->ptrs.ra[idx].fdp->non_persistent)
        {
          mr_ptrdes_t src, dst;
          mr_pointer_get_size_ptrdes (&src, idx, &mr_save_data->ptrs);
          if (src.data.ptr != NULL)
            {
              /* mr_assign_int does not assign a size field that is a NULL pointer; then the whole array is saved */
              ssize_t size_count = (src.vt_string[0] == 's') ? (ssize_t)count * fd.stype.size : (ssize_t)count;
              dst.data.ptr = &size_count;
              dst.mr_type = MR_TYPE_DETECT (typeof (size_count));
              mr_assign_int (&dst, &src);
              if (size_count <= 0)
                count = 0;
              else
                {
                  /* We get to this execution branch only if src.data.ptr != NULL.
                     In that case we will have src.vt_string set to one of four possible values:
                     1. size_field_offset
                     2. size_field_name
                     3. count_field_offset
                     4. count_field_name

                     By the first letter of this string we could determine that value is either size or count.
                     In case of size we need to normalize size to count.
                  */
                  if (src.vt_string[0] == 's')
                    size_count /= fd.stype.size;
                  if (count > size_count)
                    count = size_count;
                }
            }
          mr_save_data->ptrs.ra[idx].MR_SIZE = count * fd.stype.size;
        }
    }
  else
    {
      --fd.stype.dim.dim_count;
      memmove (&fd.stype.dim.dim[0], &fd.stype.dim.dim[1], fd.stype.dim.dim_count * sizeof (fd.stype.dim.dim[0]));
    }

  for (i = 0; i < count; )
    {
      mr_idx_t nodes_added = mr_save_inner (data + i * fd.stype.size, &fd, count - i, mr_save_data, idx);
      if (nodes_added == 0)
        return (0);
      i += nodes_added;
    }
  return (1);
}

/**
 * Abstract DFS for pointers descriptors
 * @param ptrs resizable array with pointers descriptors
 * @param processor visitor function
 * @param context untyped pointer on context passed through DFS traverse
 */
mr_status_t
mr_ptrs_dfs_impl (mr_ptrdes_t * ptrs, mr_ptrdes_processor_t processor, mr_ptr_t context, mr_idx_t start)
{
  int level = 0;
  mr_idx_t idx = start;
  while (idx != MR_NULL_IDX)
    {
      if (MR_SUCCESS != processor (ptrs, idx, level, MR_DFS_PRE_ORDER, context))
        return (MR_FAILURE);

      if ((ptrs[idx].first_child != MR_NULL_IDX) && !(ptrs[idx].flags & (MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE)))
        {
          idx = ptrs[idx].first_child;
          ++level;
        }
      else
        {
          if (MR_SUCCESS != processor (ptrs, idx, level, MR_DFS_POST_ORDER, context))
            return (MR_FAILURE);
          while ((ptrs[idx].next == MR_NULL_IDX) && (ptrs[idx].parent != MR_NULL_IDX))
            {
              idx = ptrs[idx].parent;
              --level;
              if (MR_SUCCESS != processor (ptrs, idx, level, MR_DFS_POST_ORDER, context))
                return (MR_FAILURE);
              if (idx == start)
                return (MR_SUCCESS);
            }
          idx = ptrs[idx].next;
        }
    }
  return (MR_SUCCESS);
}

/**
 * DFS visitor that makes the first string in the save order the owner of
 * shared string content, so a reference never precedes its target.
 * @param ptrs array with node descriptors
 * @param idx index of the node
 * @param level depth of the node
 * @param order DFS order, only post-order is handled
 * @param context unused
 * @return MR_SUCCESS
 */
static mr_status_t
mr_reorder_strings_visitor (mr_ptrdes_t * ptrs, mr_idx_t idx, int level, mr_dfs_order_t order, mr_ptr_t context)
{
  if (MR_DFS_POST_ORDER != order)
    return (MR_SUCCESS);

  mr_idx_t ref_idx = ptrs[idx].first_child;
  if ((MR_TYPE_STRING == ptrs[idx].mr_type) && (ptrs[idx].flags & MR_IS_CONTENT_REFERENCE))
    {
      if (ptrs[ref_idx].flags & MR_IS_CONTENT_REFERENCE)
        ptrs[idx].first_child = ptrs[ref_idx].first_child;
      else if (ptrs[idx].idx < ptrs[ref_idx].idx)
        {
          ptrs[idx].first_child = MR_NULL_IDX;
          ptrs[idx].flags |= MR_IS_REFERENCED;
          ptrs[idx].flags &= ~MR_IS_CONTENT_REFERENCE;
          ptrs[ref_idx].first_child = idx;
          ptrs[ref_idx].flags &= ~MR_IS_REFERENCED;
          ptrs[ref_idx].flags |= MR_IS_CONTENT_REFERENCE;
        }
    }
  return (MR_SUCCESS);
}

/**
 * Memory allocation failure test for XDR can't properly deallocate strings if it is saved as forward reference.
 * This function makes first reference on a string in DFS traverse as a primary entry and point other references
 * on this entry.
 * @param ptrs resizable array with pointers descriptors
 */
void
mr_reorder_strings (mr_ptrdes_t * ptrs)
{
  if (NULL == ptrs)
    return;
  mr_ptrs_dfs (ptrs, mr_reorder_strings_visitor, NULL);
  mr_idx_t i;
  for (i = 1; i < ptrs[0].next; ++i)
    {
      mr_idx_t ref_idx = ptrs[i].first_child;

      if ((MR_TYPE_POINTER == ptrs[i].mr_type) &&
          (ptrs[i].flags & MR_IS_CONTENT_REFERENCE) &&
          (ptrs[ref_idx].flags & MR_IS_CONTENT_REFERENCE))
        ptrs[i].first_child = ptrs[ref_idx].first_child;
    }
}

#define REMOVE_IF_EMPTY (0 MR_FOREACH (MR_ONE_SHIFT, MR_TYPE_VOID, MR_TYPE_STRUCT, MR_TYPE_ARRAY, MR_TYPE_UNION, MR_TYPE_ANON_UNION, MR_TYPE_NAMED_ANON_UNION))

/**
 * DFS visitor that unlinks empty children of structures that are not
 * referenced. Sets ptrs->vt_uintptr if a node was removed.
 * @param ptrs array with node descriptors
 * @param idx index of the node
 * @param level depth of the node
 * @param order DFS order, only post-order of structures is handled
 * @param context unused
 * @return MR_SUCCESS
 */
static mr_status_t
mr_remove_empty_node (mr_ptrdes_t * ptrs, mr_idx_t idx, int level, mr_dfs_order_t order, mr_ptr_t context)
{
  if ((MR_DFS_POST_ORDER != order) || !((MR_STRUCT_TYPES >> ptrs[idx].mr_type) & 1))
    return (MR_SUCCESS);

  if (!(ptrs[idx].flags & (MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE)))
    {
      mr_idx_t * next = &ptrs[idx].first_child;

      while (*next != MR_NULL_IDX)
        if ((ptrs[*next].first_child == MR_NULL_IDX)
            && !(ptrs[*next].flags & MR_IS_REFERENCED)
            && ((REMOVE_IF_EMPTY >> ptrs[*next].mr_type) & 1))
          {
            ptrs->vt_uintptr = true;
            /* empty node found - unchain it from previous node */
            *next = ptrs[*next].next;
          }
        else
          next = &ptrs[*next].next;
    }

  return (MR_SUCCESS);
}

/**
 * DFS visitor for nodes renumbering
 * @param ptrs resizable array with pointers descriptors
 * @param idx index of processed node
 * @param context untyped pointer on context passed through DFS traverse
 */
mr_status_t
mr_renumber_node (mr_ptrdes_t * ptrs, mr_idx_t idx, int level, mr_dfs_order_t order, mr_ptr_t context)
{
  if (MR_DFS_PRE_ORDER != order)
    return (MR_SUCCESS);
  mr_idx_t * idx_ = context.ptr;
  ptrs[idx].idx = (*idx_)++;
  return (MR_SUCCESS);
}

/**
 * DFS visitor that numbers nodes in the save order. Elements of pointers
 * take the field descriptor of the pointer and the size of the rest of the
 * pointed block, except char arrays, which keep the size of one element.
 * @param ra array with node descriptors
 * @param idx index of the node
 * @param level depth of the node
 * @param order DFS order, only pre-order is handled
 * @param context pointer on the counter of node indexes
 * @return MR_SUCCESS
 */
static mr_status_t
mr_update_pointers_content (mr_ptrdes_t * ra, mr_idx_t idx, int level, mr_dfs_order_t order, mr_ptr_t context)
{
  if (MR_DFS_PRE_ORDER != order)
    return (MR_SUCCESS);
  mr_idx_t * idx_ = context.ptr;
  ra[idx].idx = (*idx_)++;

  mr_idx_t parent = ra[idx].parent;
  if (ra[parent].mr_type == MR_TYPE_POINTER)
    {
      ra[idx].fdp = ra[parent].fdp;
      ra[idx].flags |= MR_IS_UNNAMED;
      /* mr_save_inner set MR_SIZE of a char array to the size of one element */
      if ((ra[idx].mr_type != MR_TYPE_POINTER) && (ra[idx].mr_type != MR_TYPE_CHAR_ARRAY))
        ra[idx].MR_SIZE = ra[parent].MR_SIZE - (ra[idx].data.uintptr - *(uintptr_t*)ra[parent].data.ptr);
    }
  return (MR_SUCCESS);
}

/**
 * There is no need to save empty nodes and possibly their parent structures
 * @param ptrs resizable array with pointers descriptors
 */
void
mr_remove_empty_nodes (mr_ptrdes_t * ptrs)
{
  ptrs->vt_uintptr = false;
  mr_ptrs_dfs (ptrs, mr_remove_empty_node, NULL);
  /* re-enumerate nodes after empty nodes removal */
  if (ptrs->vt_uintptr)
    {
      mr_idx_t idx = 1;
      mr_ptrs_dfs (ptrs, mr_renumber_node, &idx);
    }
}

/**
 * Post process void pointers and strings.
 * Set indexes to nodes according to DFS saving sequence.
 * Adjust primary etries for strings to be first in DFS sequence.
 * @param mr_save_data save routines data and lookup structures
 */
static void
mr_post_process (mr_save_data_t * mr_save_data)
{
  mr_ra_ptrdes_t * ptrs = &mr_save_data->ptrs;
  mr_idx_t idx, count = mr_save_data->ptrs.size / sizeof (mr_save_data->ptrs.ra[0]);
  for (idx = 1; idx < count; ++idx)
    {
      mr_ptrdes_t * ptrdes = &ptrs->ra[idx];
      /* Try resolve void pointers that were not resolved at save time.
         Those pointers might be saved as typed entries on a later stages. */
      switch (ptrdes->mr_type)
        {
        case MR_TYPE_POINTER:
          if (((MR_TYPE_NONE == ptrdes->mr_type_aux) || (MR_TYPE_VOID == ptrdes->mr_type_aux)) &&
              !(ptrdes->flags & MR_IS_NULL))
            {
              ptrdes->flags |= MR_IS_NULL; /* void pointers are saved as NULL */
              uintptr_t data_ptr = *(uintptr_t*)ptrdes->data.ptr;
              /* look up the address with the node of NULL pointer as the key, as mr_get_child_by_addr does */
              mr_save_data->ptrs.ra[MR_NULL_IDX].data.uintptr = data_ptr;
              mr_idx_t * bucket = (mr_idx_t*)mr_ic_find (&mr_save_data->untyped_ptrs, (uintptr_t)MR_NULL_IDX);
              if (bucket == NULL)
                break;

              /* as we put multiple addresses into one bucket,
                 we need to traverse through the list in this bucket and
                 filter out only entries with matching address */
              mr_idx_t ref_idx = MR_NULL_IDX;
              for ( ; *bucket != MR_NULL_IDX; bucket = &ptrs->ra[*bucket].idx)
                if (ptrs->ra[*bucket].data.uintptr == data_ptr)
                  {
                    if (MR_NULL_IDX == ref_idx)
                      ref_idx = *bucket; /* first entry with the matched address */
                    else if (ptrs->ra[*bucket].MR_SIZE > ptrs->ra[ref_idx].MR_SIZE)
                      ref_idx = *bucket; /* another entry, but bigger in size */
                  }
              if (MR_NULL_IDX == ref_idx)
                break;

              ptrs->ra[idx].first_child = ref_idx;
              ptrs->ra[idx].flags |= MR_IS_REFERENCE;
              ptrs->ra[ref_idx].flags |= MR_IS_REFERENCED;
            }
          break;

          /* unlink string content, but keep links from content on a parent node */
        case MR_TYPE_STRING:
          if (!(ptrdes->flags & (MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE)))
            ptrdes->first_child = MR_NULL_IDX;
          break;

        default:
          break;
        }

      /* Save procedure creates additional entries for strings content required for pointers resolution.
         Those additional entries are not required for serialization process and we remove them here, but
         before that we need to update all references on string content.
      */
      if (ptrdes->flags & MR_IS_REFERENCE)
        {
          mr_idx_t ref_parent = ptrs->ra[ptrdes->first_child].parent;
          if (ref_parent != MR_NULL_IDX)
            if (MR_TYPE_STRING == ptrs->ra[ref_parent].mr_type)
              {
                /* move ref_idx on a parent node (of type MR_TYPE_STRING) */
                ptrdes->first_child = ref_parent;
                /* mark that this is a reference on content, but not on an entry itself */
                ptrdes->flags &= ~MR_IS_REFERENCE;
                ptrdes->flags |= MR_IS_CONTENT_REFERENCE;
                /* mark parent entry as referenced */
                ptrs->ra[ref_parent].flags |= MR_IS_REFERENCED;
              }
        }
    }

  for (idx = 1; idx < count; ++idx)
    ptrs->ra[idx].idx = 0;

  idx = 1;
  mr_ptrs_dfs (mr_save_data->ptrs.ra, mr_update_pointers_content, &idx); /* enumeration of nodes should be done only after strings processing */
}

/**
 * MR_TYPE_POINTER saving handler. Sets the size of the block of the pointer
 * or marks it as NULL. The elements are saved later by mr_save_pointer_content.
 * @param mr_save_data save routines data and lookup structures
 */
static mr_idx_t
mr_save_pointer (mr_save_data_t * mr_save_data)
{

  mr_idx_t idx = mr_save_data->ptrs.size / sizeof (mr_save_data->ptrs.ra[0]) - 1;
  void ** data = mr_save_data->ptrs.ra[idx].data.ptr;

  if (NULL == *data)
    mr_save_data->ptrs.ra[idx].flags |= MR_IS_NULL; /* return empty node if pointer is NULL */
  else
    {
      mr_ptrdes_t src, dst;
      mr_ptrdes_t * ptrdes = &mr_save_data->ptrs.ra[idx];
      /* at first attempt to save pointer we need to determine size of structure */
      mr_size_t element_size = mr_type_size (ptrdes->mr_type_aux);
      mr_td_t * tdp = ptrdes->fdp ? ptrdes->fdp->stype.tdp : NULL;
      if ((0 == element_size) && tdp)
        element_size = tdp->size;
      ptrdes->MR_SIZE = element_size;

      /* pointers might have associated field with the size for resizable arrays.
         name or offset of the size field is stored in 'res' of field meta-data,
         'res_type' is one of size_field_name, size_field_offset, count_field_name
         or count_field_offset */
      mr_pointer_get_size_ptrdes (&src, idx, &mr_save_data->ptrs);
      if (src.data.ptr != NULL)
        {
          dst.data.ptr = &ptrdes->MR_SIZE;
          dst.mr_type = MR_TYPE_DETECT (typeof (ptrdes->MR_SIZE));
          mr_assign_int (&dst, &src);
	  /*
	    if pointer discriminated by count (count_field_offset or count_field_name
	    fields of mr_ptr_t) we need to scale MR_SIZE by element_size,
	    void has no elements, so a count of a void pointer is a number of bytes
	  */
          if ((src.vt_string[0] == 'c') && (MR_TYPE_VOID != ptrdes->mr_type_aux))
            ptrdes->MR_SIZE *= element_size;
        }

      if ((0 == element_size) || (ptrdes->MR_SIZE < element_size))
        ptrdes->flags |= MR_IS_NULL;
    }
  return (1);
}  

/**
 * Public function. Calls save scheduler and frees lookup tables.
 * @param data a pointer on data
 * @param fdp a ponter of field descriptor
 * @return pointer on array of mr_ptrdes_t (pointer descriptors) 
 */
mr_ptrdes_t *
mr_save (void * data, mr_fd_t * fdp)
{
  mr_save_data_t mr_save_data;
  typeof (mr_save_data.ptrs.size) i;
  mr_res_t context = {
    .data = { &mr_save_data.ptrs },
    .type = "mr_ra_ptrdes_t",
    .MR_SIZE = sizeof (mr_ra_ptrdes_t),
  };

  memset (&mr_save_data, 0, sizeof (mr_save_data));
  if (NULL == data)
    return (NULL);

  mr_add_ptr_to_list (&mr_save_data.ptrs); /* add first descriptor that plays a role of NULL pointer */
  if (NULL == mr_save_data.ptrs.ra)
    return (NULL);

#define MR_IC_METHOD MR_IC_HASH
  mr_ic_new (&mr_save_data.untyped_ptrs, mr_typed_ptrdes_get_hash, mr_untyped_ptrdes_cmp, "uintptr", MR_IC_METHOD, &context);
  mr_ic_new (&mr_save_data.union_discriminators, mr_uds_get_hash, mr_uds_cmp, "uintptr", MR_IC_METHOD, &context);

  fdp->unnamed = true;
  mr_idx_t nodes_added = mr_save_inner (data, fdp, 1, &mr_save_data, MR_NULL_IDX);

  if (nodes_added > 0)
    {
      for (i = 1; i < mr_save_data.ptrs.size / sizeof (mr_save_data.ptrs.ra[0]); ++i)
        if ((MR_TYPE_POINTER == mr_save_data.ptrs.ra[i].mr_type) &&
            (MR_TYPE_VOID != mr_save_data.ptrs.ra[i].mr_type_aux) &&
            (MR_TYPE_NONE != mr_save_data.ptrs.ra[i].mr_type_aux) &&
            !(mr_save_data.ptrs.ra[i].flags & MR_IS_NULL))
          {
            nodes_added = mr_save_pointer_content (&mr_save_data, i);
            if (nodes_added == 0)
              break;
          }
      if (nodes_added > 0)
        mr_post_process (&mr_save_data);
    }

  for (i = mr_save_data.ptrs.size / sizeof (mr_save_data.ptrs.ra[0]) - 1; i > 0; --i)
    mr_ud_free (&mr_save_data.ptrs.ra[i]);

  if ((nodes_added == 0) && (mr_save_data.ptrs.ra != NULL))
    {
      MR_FREE (mr_save_data.ptrs.ra);
      mr_save_data.ptrs.ra = NULL;
    }

  if (mr_save_data.mr_ra_ud != NULL)
    MR_FREE (mr_save_data.mr_ra_ud);

  mr_ic_free (&mr_save_data.union_discriminators);
  mr_ic_free (&mr_save_data.untyped_ptrs);

  if (mr_save_data.ptrs.ra != NULL)
    {
      static mr_td_t mr_ptrdes_t_td = { .type.str = "mr_ptrdes_t" };
      static mr_fd_t mr_ptrdes_t_fd = { .stype.tdp = &mr_ptrdes_t_td };
      mr_save_data.ptrs.ra[0].fdp = &mr_ptrdes_t_fd;
      mr_save_data.ptrs.ra[0].mr_type = MR_TYPE_STRUCT;
      mr_save_data.ptrs.ra[0].data.ptr = mr_save_data.ptrs.ra;
      mr_save_data.ptrs.ra[0].MR_SIZE = mr_save_data.ptrs.size;
      mr_save_data.ptrs.ra[0].next = mr_save_data.ptrs.size / sizeof (mr_save_data.ptrs.ra[0]);
    }

  return (mr_save_data.ptrs.ra);
}

/**
 * Init IO handlers Table
 */
static mr_save_handler_t mr_save_handler[MR_TYPE_LAST] =
  {
    [MR_TYPE_FUNC] = mr_save_func,
    [MR_TYPE_FUNC_TYPE] = mr_save_func,
    [MR_TYPE_STRING] = mr_save_string,
    [MR_TYPE_ENUM] = mr_save_enum,
    [MR_TYPE_STRUCT] = mr_save_struct,
    [MR_TYPE_ARRAY] = mr_save_array,
    [MR_TYPE_POINTER] = mr_save_pointer,
    [MR_TYPE_UNION] = mr_save_union,
    [MR_TYPE_ANON_UNION] = mr_save_union,
    [MR_TYPE_NAMED_ANON_UNION] = mr_save_union,
  };
