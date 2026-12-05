/* -*- C -*- */
/* I hate this bloody country. Smash. */
/* This file is a part of Metaresc project */

#include <stdio.h>
#include <stdbool.h>

#include <metaresc.h>
#include <mr_save.h>
#include <mr_stringify.h>

#define COMPLEX_REAL_IMAG_DELIMITER " + "
#define JSON_INDENT_SPACES (2)
#define JSON_INDENT_TEMPLATE "%*s"
#define JSON_NULL "null"

#define JSON_QUOTE_CHAR_PATTERN "\\u%04x"
#define JSON_BITMASK_DELIMITER " | "

/**
 * Appends a char as a one character JSON string with escapes.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
static int
json_printf_char (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  unsigned char c = *(unsigned char*)ptrdes->data.ptr;
  char mapped = mr_esc_char_map[c];
  int count = 0;

  count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, '"'));
  if (c == '"')
    mapped = c;
  if (mapped)
    {
      count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, '\\'));
      count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, mapped));
    }
  else if (isprint (c))
    count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, c));
  else
    count += TRY_CATCH_THROW (mr_ra_printf (mr_ra_str, JSON_QUOTE_CHAR_PATTERN, c));
  count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, '"'));
  return (count);
}

/**
 * Appends a float complex value as a JSON string 'real + imag I'.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
static int
json_printf_complex_float (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  int count = 0;

  count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, '"'));
  count += TRY_CATCH_THROW (mr_ra_printf_complex_float (mr_ra_str, ptrdes, COMPLEX_REAL_IMAG_DELIMITER));
  count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, '"'));
  
  return (count);
}

/**
 * Appends a double complex value as a JSON string 'real + imag I'.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
static int
json_printf_complex_double (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  int count = 0;

  count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, '"'));
  count += TRY_CATCH_THROW (mr_ra_printf_complex_double (mr_ra_str, ptrdes, COMPLEX_REAL_IMAG_DELIMITER));
  count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, '"'));
  
  return (count);
}

/**
 * Appends a long double complex value as a JSON string 'real + imag I'.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
static int
json_printf_complex_long_double_t (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  int count = 0;

  count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, '"'));
  count += TRY_CATCH_THROW (mr_ra_printf_complex_long_double_t (mr_ra_str, ptrdes, COMPLEX_REAL_IMAG_DELIMITER));
  count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, '"'));
  
  return (count);
}

/**
 * Appends a char array as a JSON string. The array may be not zero
 * terminated.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
static int
json_printf_char_array (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  return (mr_ra_printf_quote_char_array (mr_ra_str, ptrdes, JSON_QUOTE_CHAR_PATTERN, true));
}

/**
 * Appends a string as a JSON string.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
static int
json_printf_string (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  return (mr_ra_printf_quote_string (mr_ra_str, *(char**)ptrdes->data.ptr, JSON_QUOTE_CHAR_PATTERN, true));
}

/**
 * Appends a bitmask enum as a JSON string of names joined with '|'.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
static int
json_printf_bitmask (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  int count = 0;

  count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, '"'));
  count += TRY_CATCH_THROW (mr_ra_printf_bitmask (mr_ra_str, ptrdes, JSON_BITMASK_DELIMITER));
  count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, '"'));
  
  return (count);
}

/**
 * Appends the value of a bit-field, enums as a JSON string of names.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
static int
json_printf_bitfield (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  if (MR_TYPE_ENUM == ptrdes->mr_type_aux)
    {
      mr_ptrdes_t _ptrdes = *ptrdes;
      mr_uintmax_t value;

      mr_save_bitfield_value (ptrdes, &value);
      _ptrdes.data.ptr = &value;
      return (json_printf_bitmask (mr_ra_str, &_ptrdes));
    }

  return (mr_ra_printf_bitfield (mr_ra_str, ptrdes, JSON_BITMASK_DELIMITER));
}

/**
 * Opens a structure with '{'. The closing brace is stored in the node for
 * the post-order pass.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
static int
json_printf_struct (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  ptrdes->vt_string = "}";
  ptrdes->value_type = MR_VT_STRING;
  return (mr_ra_append_string (mr_ra_str, "{\n"));
}

/**
 * Appends a function pointer as a JSON string with its name or address.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
static int
json_printf_func (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  const char * func_str = mr_serialize_func (*(void**)ptrdes->data.ptr);

  if (func_str) /* pointer serialized as name */
    return (mr_ra_printf (mr_ra_str, "\"%s\"", func_str));
  else
    return (mr_ra_printf (mr_ra_str, "\"0x%llx\"", (unsigned long long int)*(uintptr_t*)ptrdes->data.ptr));
}

/**
 * Opens an array or pointer with '['. The closing bracket is stored in the
 * node for the post-order pass.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
static int
json_printf_array (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  ptrdes->vt_string = "]";
  ptrdes->value_type = MR_VT_STRING;
  return (mr_ra_append_string (mr_ra_str, "[\n"));
}

/**
 * Appends a placeholder for a void node: '{}' for records, unions and
 * arrays, null for pointers, 0 otherwise.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
static int
json_printf_void (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  if (NULL == ptrdes->fdp)
    return (mr_ra_append_string (mr_ra_str, JSON_NULL));

  switch (ptrdes->fdp->stype.mr_type_class)
    {
    case MR_RECORD_TYPE_CLASS:
    case MR_UNION_TYPE_CLASS:
    case MR_ARRAY_TYPE_CLASS:
      return (mr_ra_append_string (mr_ra_str, "{}"));
    case MR_POINTER_TYPE_CLASS:
      return (mr_ra_append_string (mr_ra_str, JSON_NULL));
    default:
      return (mr_ra_append_char (mr_ra_str, '0'));
    }
}

static mr_ra_printf_t json_save_tbl[MR_TYPE_LAST] = {
  [MR_TYPE_NONE] = mr_ra_printf_void,
  [MR_TYPE_VOID] = json_printf_void,
  [MR_TYPE_ENUM] = json_printf_bitmask,
  [MR_TYPE_BITFIELD] = json_printf_bitfield,
  [MR_TYPE_BOOL] = mr_ra_printf_bool,
  [MR_TYPE_INT8] = mr_ra_printf_int8_t,
  [MR_TYPE_UINT8] = mr_ra_printf_uint8_t,
  [MR_TYPE_INT16] = mr_ra_printf_int16_t,
  [MR_TYPE_UINT16] = mr_ra_printf_uint16_t,
  [MR_TYPE_INT32] = mr_ra_printf_int32_t,
  [MR_TYPE_UINT32] = mr_ra_printf_uint32_t,
  [MR_TYPE_INT64] = mr_ra_printf_int64_t,
  [MR_TYPE_UINT64] = mr_ra_printf_uint64_t,
  [MR_TYPE_INT128] = mr_ra_printf_int128_t,
  [MR_TYPE_UINT128] = mr_ra_printf_uint128_t,
  [MR_TYPE_FLOAT] = mr_ra_printf_float,
  [MR_TYPE_COMPLEX_FLOAT] = json_printf_complex_float,
  [MR_TYPE_DOUBLE] = mr_ra_printf_double,
  [MR_TYPE_COMPLEX_DOUBLE] = json_printf_complex_double,
  [MR_TYPE_LONG_DOUBLE] = mr_ra_printf_long_double_t,
  [MR_TYPE_COMPLEX_LONG_DOUBLE] = json_printf_complex_long_double_t,
  [MR_TYPE_CHAR] = json_printf_char,
  [MR_TYPE_CHAR_ARRAY] = json_printf_char_array,
  [MR_TYPE_STRING] = json_printf_string,
  [MR_TYPE_STRUCT] = json_printf_struct,
  [MR_TYPE_FUNC] = json_printf_func,
  [MR_TYPE_FUNC_TYPE] = json_printf_func,
  [MR_TYPE_ARRAY] = json_printf_array,
  [MR_TYPE_POINTER] = json_printf_array,
  [MR_TYPE_UNION] = json_printf_struct,
  [MR_TYPE_ANON_UNION] = json_printf_struct,
  [MR_TYPE_NAMED_ANON_UNION] = json_printf_struct,
};

/**
 * Prints the beginning of a node: indent, '"name": ' for fields of
 * structures, and the value. A reference is printed as the index of its
 * target, a content reference as the negative index.
 * @param ptrs array with node descriptors
 * @param idx index of the node
 * @param level depth of the node
 * @param mr_ra_str output string
 * @return status
 */
static mr_status_t
json_pre_print_node (mr_ptrdes_t * ptrs, mr_idx_t idx, int level, mr_rarray_t * mr_ra_str)
{
  mr_ra_printf_t save_handler = NULL;
  
  if ((ptrs[idx].mr_type >= 0) && (ptrs[idx].mr_type < MR_TYPE_LAST))
    save_handler = json_save_tbl[ptrs[idx].mr_type];

  if (NULL == save_handler)
    {
      save_handler = mr_ra_printf_void;
      MR_MESSAGE (MR_LL_WARN, MR_MESSAGE_UNSUPPORTED_NODE_TYPE, ptrs[idx].mr_type);
    }

  ptrs[idx].value_type = MR_VT_VOID;
  ptrs[idx].vt_intptr = 0;

  if (mr_ra_printf (mr_ra_str, JSON_INDENT_TEMPLATE, MR_LIMIT_LEVEL (level) * JSON_INDENT_SPACES, "") < 0)
    return (MR_FAILURE);
  
  bool unnamed = !!(ptrs[idx].flags & MR_IS_UNNAMED);
  mr_idx_t parent = ptrs[idx].parent;
  if (unnamed && (parent != MR_NULL_IDX))
    if ((MR_STRUCT_TYPES >> ptrs[parent].mr_type) & 1)
      unnamed = false;
  
  if (!unnamed)
    {
      if (mr_ra_append_char (mr_ra_str, '"') < 0)
        return (MR_FAILURE);
      char * name = ptrs[idx].fdp ? ptrs[idx].fdp->name.str : MR_DEFAULT_NODE_NAME;
      if (mr_ra_append_string (mr_ra_str, name) < 0)
        return (MR_FAILURE);
      if (mr_ra_append_string (mr_ra_str, "\": ") < 0)
        return (MR_FAILURE);
    }

  if (ptrs[idx].flags & (MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE))
    {
      if (ptrs[idx].flags & MR_IS_CONTENT_REFERENCE)
        if (mr_ra_append_char (mr_ra_str, '-') < 0)
          return (MR_FAILURE);
      if (mr_ra_printf (mr_ra_str, "%" SCNu32, (uint32_t)ptrs[ptrs[idx].first_child].idx) < 0)
        return (MR_FAILURE);
    }
  else if (ptrs[idx].flags & MR_IS_NULL)
    {
      if (mr_ra_append_string (mr_ra_str, JSON_NULL) < 0)
        return (MR_FAILURE);
    }
  else if (save_handler (mr_ra_str, &ptrs[idx]) < 0)
    return (MR_FAILURE);
  
  return (MR_SUCCESS);
}

/**
 * Prints the end of a node: the closing bracket stored by the pre-order pass,
 * a comma if a sibling follows, and a new line.
 * @param ptrs array with node descriptors
 * @param idx index of the node
 * @param level depth of the node
 * @param mr_ra_str output string
 * @return status
 */
static mr_status_t
json_post_print_node (mr_ptrdes_t * ptrs, mr_idx_t idx, int level, mr_rarray_t * mr_ra_str)
{
  if (ptrs[idx].vt_string)
    if (mr_ra_printf (mr_ra_str, JSON_INDENT_TEMPLATE, MR_LIMIT_LEVEL (level) * JSON_INDENT_SPACES + 1, ptrs[idx].vt_string) < 0)
      return (MR_FAILURE);

  if (ptrs[idx].next != MR_NULL_IDX)
    if (mr_ra_append_char (mr_ra_str, ',') < 0)
      return (MR_FAILURE);

  if (mr_ra_append_char (mr_ra_str, '\n') < 0)
    return (MR_FAILURE);

  return (MR_SUCCESS);
}

/**
 * DFS visitor that prints a node in JSON.
 * @param ptrs array with node descriptors
 * @param idx index of the node
 * @param level depth of the node
 * @param order DFS order
 * @param context output string
 * @return status
 */
static mr_status_t
json_print_node (mr_ptrdes_t * ptrs, mr_idx_t idx, int level, mr_dfs_order_t order, mr_ptr_t context)
{
  mr_rarray_t * mr_ra_str = context.ptr;

  switch (order)
    {
    case MR_DFS_PRE_ORDER:
      return (json_pre_print_node (ptrs, idx, level, mr_ra_str));
    case MR_DFS_POST_ORDER:
      return (json_post_print_node (ptrs, idx, level, mr_ra_str));
    default:
      return (MR_FAILURE);
    }
}

/**
 * Serializes a saved graph into JSON.
 * @param ptrs saved graph
 * @return newly allocated string or NULL on error
 */
char *
mr_json_save (mr_ptrdes_t * ptrs)
{
  if (NULL == ptrs)
    return (NULL);

  mr_rarray_t mr_ra_str = {
    .data = { mr_strdup ("") },
    .MR_SIZE = sizeof (""),
    .type = "string",
    .alloc_size = sizeof (""),
  };

  if (NULL == mr_ra_str.data.string)
    return (NULL);

  if (MR_SUCCESS != mr_ptrs_dfs (ptrs, json_print_node, &mr_ra_str))
    {
      if (mr_ra_str.data.string)
        MR_FREE (mr_ra_str.data.string);
      return (NULL);
    }

  return (mr_ra_str.data.string);
}
