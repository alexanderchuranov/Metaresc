/* -*- C -*- */
/* I hate this bloody country. Smash. */
/* This file is a part of Metaresc project */

#include <math.h>
#include <stdbool.h>

#ifndef __USE_XOPEN2K8
#define __USE_XOPEN2K8
#endif /* __USE_XOPEN2K8 */

#include <string.h>

#ifdef HAVE_CONFIG_H
#include <mr_config.h>
#endif /* HAVE_CONFIG_H */

#ifdef HAVE_DLFCN_H
#define __USE_GNU
#include <dlfcn.h>
#endif /* HAVE_DLFCN_H */

#include <metaresc.h>
#include <mr_stringify.h>
#include <mr_ic.h>

/**
 * Prints nothing for a void node.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return 0
 */
int mr_ra_printf_void (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  return (0);
}

/**
 * Appends a bool value as 'true' or 'false'.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
int mr_ra_printf_bool_default (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  return (*(bool*)ptrdes->data.ptr ?
          mr_ra_append_string (mr_ra_str, "true") :
          mr_ra_append_string (mr_ra_str, "false"));
}

/*
  Defines int mr_ra_printf_<TYPE>_default (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
  that appends a value of TYPE formatted with TMPLT.
  It returns the number of appended characters or -1 on error.
*/
#define MR_RA_PRINTF_TMPLT(TYPE, TMPLT)					\
  int mr_ra_printf_ ## TYPE ## _default (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)	\
  { return (mr_ra_printf (mr_ra_str, TMPLT, *(TYPE *)ptrdes->data.ptr)); }

/*
  Defines int mr_ra_printf_<TYPE>_default (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
  for floating point TYPE. A negative zero is printed as -0.0: the text loaders
  read -0 as the integer zero, which has no sign.
*/
#define MR_RA_PRINTF_FLOAT_TMPLT(TYPE, TMPLT)				\
  int mr_ra_printf_ ## TYPE ## _default (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)	\
  {									\
    TYPE value = *(TYPE *)ptrdes->data.ptr;				\
    if ((0 == value) && __builtin_signbit (value))			\
      return (mr_ra_append_string (mr_ra_str, "-0.0"));		\
    return (mr_ra_printf (mr_ra_str, TMPLT, value));			\
  }

MR_RA_PRINTF_FLOAT_TMPLT (float, "%." MR_STRINGIFY_READONLY (MR_FLT_DIG) "g");
MR_RA_PRINTF_FLOAT_TMPLT (double, "%." MR_STRINGIFY_READONLY (MR_DBL_DIG) "g");
MR_RA_PRINTF_FLOAT_TMPLT (long_double_t, "%." MR_STRINGIFY_READONLY (MR_LDBL_DIG) "Lg");

MR_RA_PRINTF_TMPLT (int8_t, "%" SCNi8);
MR_RA_PRINTF_TMPLT (uint8_t, "%" SCNu8);
MR_RA_PRINTF_TMPLT (int16_t, "%" SCNi16);
MR_RA_PRINTF_TMPLT (uint16_t, "%" SCNu16);
MR_RA_PRINTF_TMPLT (int32_t, "%" SCNi32);
MR_RA_PRINTF_TMPLT (uint32_t, "%" SCNu32);
MR_RA_PRINTF_TMPLT (int64_t, "%" SCNi64);
MR_RA_PRINTF_TMPLT (uint64_t, "%" SCNu64);

/**
 * Converts an unsigned integer to a decimal string. The digits are written
 * backwards from the end of the buffer.
 * @param out end of the output buffer
 * @param value value to convert
 * @return pointer on the first digit
 */
char *
mr_uintmaxtostr (char * out, mr_uintmax_t value)
{
  *--out = 0;
  do {
    *--out = '0' + value % 10;
    value /= 10;
  } while (value != 0);
  return (out);
}

/**
 * Appends a signed 128 bit integer in decimal.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
int mr_ra_printf_int128_t_default (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  mr_intmax_t value = *(mr_intmax_t*)ptrdes->data.ptr;
  char buffer[(sizeof (value) * 12 + 4) / 5 + sizeof ("-")]; /* log10 (256) = 12/5 */
  bool negative = (value < 0);
  /* the magnitude of the minimal value does not fit into the signed type, so negate it as unsigned */
  mr_uintmax_t magnitude = negative ? -(mr_uintmax_t)value : (mr_uintmax_t)value;
  char * out = mr_uintmaxtostr (&buffer[sizeof (buffer)], magnitude);
  if (negative)
    *--out = '-';
  return (mr_ra_append_string (mr_ra_str, out));
}

/**
 * Appends an unsigned 128 bit integer in decimal.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
int mr_ra_printf_uint128_t_default (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  mr_uintmax_t value = *(mr_uintmax_t*)ptrdes->data.ptr;
  char buffer[(sizeof (value) * 12 + 4) / 5 + sizeof ("-")]; /* log10 (256) = 12/5 */
  char * out = mr_uintmaxtostr (&buffer[sizeof (buffer)], value);
  return (mr_ra_append_string (mr_ra_str, out));
}

/*
  Defines int mr_ra_printf_complex_<SUFFIX> (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes, char * delimiter)
  that appends a complex TYPE value as 'real <delimiter> imag I'. Zero parts are omitted,
  a unit imaginary part is printed as 'I' and NaN as 'NAN'.
  It returns the number of appended characters or -1 on error.
*/
#define MR_RA_PRINTF_COMPLEX(TYPE, SUFFIX)				\
  int mr_ra_printf_complex_ ## SUFFIX (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes, char * delimiter)	\
  {									\
    int count = 0;							\
    mr_ptrdes_t _ptrdes = *ptrdes;					\
    TYPE real = __real__ *(complex TYPE *)ptrdes->data.ptr;		\
    TYPE imag = __imag__ *(complex TYPE *)ptrdes->data.ptr;		\
    if (__builtin_isnan (real) || __builtin_isnan (imag))		\
      return (TRY_CATCH_THROW (mr_ra_append_string (mr_ra_str, "NAN"))); \
    if (real != 0)							\
      {									\
        _ptrdes.data.ptr = &real;					\
        count += TRY_CATCH_THROW (mr_ra_printf_ ## SUFFIX (mr_ra_str, &_ptrdes)); \
        if (imag != 0)							\
          count += TRY_CATCH_THROW (mr_ra_append_string (mr_ra_str, delimiter)); \
      }									\
    if (imag != 0)							\
      {									\
        _ptrdes.data.ptr = &imag;					\
        if (imag != 1)							\
          count += TRY_CATCH_THROW (mr_ra_printf_ ## SUFFIX (mr_ra_str, &_ptrdes)); \
        count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, 'I'));	\
      }									\
    if ((real == 0) && (imag == 0))					\
      count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, '0'));	\
    return (count);							\
  }

MR_RA_PRINTF_COMPLEX (float, float)
  MR_RA_PRINTF_COMPLEX (double, double)
  MR_RA_PRINTF_COMPLEX (long double, long_double_t)

/*
  Defines int mr_ra_printf_<TYPE> (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
  that appends a value with the output format set in mr_conf.output_format or
  with mr_ra_printf_<TYPE>_default.
  It returns the number of appended characters or -1 on error.
*/
#define MR_RA_PRINTF_TYPE(TYPE)        MR_RA_PRINTF_TYPE_ (TYPE, MR_TYPE_DETECT (TYPE))
#define MR_RA_PRINTF_TYPE_(TYPE, MR_TYPE)				\
  int mr_ra_printf_ ## TYPE (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes) { \
    if (mr_conf.output_format[MR_TYPE])					\
      return (mr_conf.output_format[MR_TYPE](mr_ra_str, ptrdes));	\
    return (mr_ra_printf_ ## TYPE ## _default (mr_ra_str, ptrdes));	\
  }

MR_FOREACH (MR_RA_PRINTF_TYPE, int8_t, uint8_t, int16_t, uint16_t, int32_t, uint32_t, int64_t, uint64_t, float, double, long_double_t)
MR_RA_PRINTF_TYPE_ (bool, MR_TYPE_BOOL);
MR_RA_PRINTF_TYPE_ (int128_t, MR_TYPE_INT128);
MR_RA_PRINTF_TYPE_ (uint128_t, MR_TYPE_UINT128);

/**
 * Appends an enum value by name. A value without a name is appended as an
 * integer with a warning.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @return number of appended characters or -1 on error
 */
int mr_ra_printf_enum (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes)
{
  mr_td_t * tdp = ptrdes->fdp ? ptrdes->fdp->stype.tdp : NULL;
  mr_type_t mr_type = MR_TYPE_UINT8;

  /* check whether type descriptor was found */
  if (tdp)
    {
      mr_enum_value_t value = mr_get_enum_value (tdp, ptrdes->data.ptr);
      mr_ed_t * edp = mr_get_enum_by_value (tdp, value);
      if (edp)
        if (edp->name.str)
          return (mr_ra_append_string (mr_ra_str, edp->name.str));
      char * name = ptrdes->fdp ? ptrdes->fdp->name.str : MR_DEFAULT_NODE_NAME;
      MR_MESSAGE (MR_LL_WARN, MR_MESSAGE_SAVE_ENUM, value, tdp->type.str, name);
      mr_type = tdp->param.enum_param.mr_type_effective;
    }
  /* save as integer otherwise */
  switch (mr_type)
    {
#define MR_RA_PRINTF_INT(TYPE) MR_RA_PRINTF_INT_ (TYPE, MR_TYPE_DETECT (TYPE))
#define MR_RA_PRINTF_INT_(TYPE, MR_TYPE) case MR_TYPE: return (mr_ra_printf_ ## TYPE (mr_ra_str, ptrdes));
      MR_FOREACH (MR_RA_PRINTF_INT, int8_t, uint8_t, int16_t, uint16_t, int32_t, uint32_t, int64_t, uint64_t);
      MR_RA_PRINTF_INT_ (int128_t, MR_TYPE_INT128);
      MR_RA_PRINTF_INT_ (uint128_t, MR_TYPE_UINT128);
    default: return (-1);
    }
}

/**
 * Appends a bitmask enum value as names of its bits joined with a delimiter.
 * Bits without names are appended as an integer with a warning. Other enums
 * are appended with mr_ra_printf_enum.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @param delimiter string between names
 * @return number of appended characters or -1 on error
 */
int mr_ra_printf_bitmask (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes, char * delimiter)
{
  mr_td_t * tdp = ptrdes->fdp ? ptrdes->fdp->stype.tdp : NULL;
  /* check whether type descriptor was found */
  if (NULL == tdp)
    return (mr_ra_printf_enum (mr_ra_str, ptrdes));
  if ((MR_TYPE_ENUM != tdp->mr_type) || (!tdp->param.enum_param.is_bitmask))
    return (mr_ra_printf_enum (mr_ra_str, ptrdes));

  bool first = true;
  int count = 0;
  int i;
  mr_enum_value_t value = mr_get_enum_value (tdp, ptrdes->data.ptr);
      
  if (0 == value._unsigned)
    return (mr_ra_printf_enum (mr_ra_str, ptrdes));

  for (i = 0; i < tdp->param.enum_param.enums_count; ++i)
    if (value._unsigned & tdp->param.enum_param.enums[i]->value._unsigned)
      {
        if (first)
          first = false;
        else
          count += TRY_CATCH_THROW (mr_ra_append_string (mr_ra_str, delimiter));
        count += TRY_CATCH_THROW (mr_ra_append_string (mr_ra_str, tdp->param.enum_param.enums[i]->name.str));
        value._unsigned ^= tdp->param.enum_param.enums[i]->value._unsigned;
        if (0 == value._unsigned)
          break;
      }

  if (0 != value._unsigned)
    {
      mr_ptrdes_t _ptrdes = { .data = { &value } };
      char * name = ptrdes->fdp ? ptrdes->fdp->name.str : MR_DEFAULT_NODE_NAME;
      MR_MESSAGE (MR_LL_WARN, MR_MESSAGE_SAVE_ENUM, value, tdp->type.str, name);
      if (!first)
        count += TRY_CATCH_THROW (mr_ra_append_string (mr_ra_str, delimiter));
      
#define CASE_PRINT_BY_TYPE(TYPE) CASE_PRINT_BY_TYPE_ (TYPE, MR_TYPE_DETECT (TYPE))
#define CASE_PRINT_BY_TYPE_(TYPE, MR_TYPE)				\
      case MR_TYPE:							\
        count += TRY_CATCH_THROW (mr_ra_printf_ ## TYPE (mr_ra_str, &_ptrdes)); \
        break;
      
      switch (tdp->param.enum_param.mr_type_effective)
        {
          MR_FOREACH (CASE_PRINT_BY_TYPE, int8_t, uint8_t, int16_t, uint16_t, int32_t, uint32_t, int64_t, uint64_t);
          CASE_PRINT_BY_TYPE_ (int128_t, MR_TYPE_INT128);
          CASE_PRINT_BY_TYPE_ (uint128_t, MR_TYPE_UINT128);
        default: break;
        }
    }
  return (count);
}

/**
 * Appends the value of a bit-field as an integer, a bool or an enum.
 * @param mr_ra_str output string
 * @param ptrdes node descriptor
 * @param delimiter string between names of a bitmask enum
 * @return number of appended characters or -1 on error
 */
int mr_ra_printf_bitfield (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes, char * delimiter)
{
  mr_ptrdes_t _ptrdes = *ptrdes;
  int count = 0;
  mr_uintmax_t value;

  mr_save_bitfield_value (ptrdes, &value);
  _ptrdes.data.ptr = &value;

  switch (ptrdes->mr_type_aux)
    {
      MR_FOREACH (CASE_PRINT_BY_TYPE, int8_t, uint8_t, int16_t, uint16_t, int32_t, uint32_t, int64_t, uint64_t);
      CASE_PRINT_BY_TYPE_ (bool, MR_TYPE_BOOL);
      CASE_PRINT_BY_TYPE_ (int128_t, MR_TYPE_INT128);
      CASE_PRINT_BY_TYPE_ (uint128_t, MR_TYPE_UINT128);

    case MR_TYPE_ENUM:
      count += mr_ra_printf_bitmask (mr_ra_str, &_ptrdes, delimiter);
      break;
    default: break;
    }
  return (count);
}  

TYPEDEF_STRUCT (mr_func_name_t,
                ANON_UNION (),
                (uintptr_t, func_),
                (void *, func),
                END_ANON_UNION (),
                (const char *, name)
                );

TYPEDEF_STRUCT (mr_ra_fn_t,
                (mr_func_name_t *, ra, , , { .size_field_offset = offsetof (mr_ra_fn_t, size) }, "size_field_offset"),
                (ssize_t, size),
                (ssize_t, alloc_size)
                );

/**
 * Hash function for the cache of function names. Elements are indexes in the
 * array of function descriptors.
 * @param x index of a function descriptor
 * @param context array of function descriptors
 * @return hash value of the function pointer
 */
mr_hash_value_t
mr_fn_get_hash (const mr_ptr_t x, const void * context)
{
  const mr_ra_fn_t * ra_fn = context;
  return (ra_fn->ra[x.intptr].func_);
}

/**
 * Compares function descriptors by function pointer.
 * @param x index of a function descriptor
 * @param y index of another function descriptor
 * @param context array of function descriptors
 * @return comparation sign
 */
int
mr_fn_cmp (const mr_ptr_t x, const mr_ptr_t y, const void * context)
{
  const mr_ra_fn_t * ra_fn = context;
  return ((ra_fn->ra[x.intptr].func > ra_fn->ra[y.intptr].func) - (ra_fn->ra[x.intptr].func < ra_fn->ra[y.intptr].func));
}

static mr_ic_t cache = { .ic_type = MR_IC_UNINITIALIZED, };
static mr_ra_fn_t ra_fn = { .ra = NULL, .size = 0, .alloc_size = 0, };

/**
 * Frees the cache of function names on exit.
 */
static void __attribute__ ((destructor))
mr_fn_cache_cleanup (void)
{
  if (ra_fn.ra)
    MR_FREE (ra_fn.ra);
  ra_fn.ra = NULL;
  ra_fn.size = ra_fn.alloc_size = 0;
  mr_ic_free (&cache);
}

/**
 * Finds the name of a function by its address with dladdr. The name is used
 * only if dlsym resolves it back to the same address. Results are cached if
 * mr_conf.cache_func_resolve is set.
 * @param func function pointer
 * @return function name or NULL if it can not be resolved
 */
const char * mr_serialize_func (void * func)
{
#ifdef HAVE_LIBDL
  mr_func_name_t * new_fn = NULL;

  if (mr_conf.cache_func_resolve)
    {
      intptr_t idx = ra_fn.size / sizeof (ra_fn.ra[0]);

      new_fn = mr_rarray_allocate_element ((void*)&ra_fn.ra, &ra_fn.size, &ra_fn.alloc_size, sizeof (ra_fn.ra[0]));
      if (new_fn)
        {
          new_fn->func = func;
          new_fn->name = NULL;
      
          if (MR_IC_UNINITIALIZED == cache.ic_type)
            {
              mr_res_t context = {
                .data = { &ra_fn, },
                .type = "mr_ra_fn_t",
                .MR_SIZE = sizeof (ra_fn),
              };
              mr_ic_new (&cache, mr_fn_get_hash, mr_fn_cmp, "intptr", MR_IC_HASH, &context);
            }
          mr_ptr_t * add = mr_ic_add (&cache, idx);
          if (add != NULL)
            if (add->intptr != idx)
              {
                ra_fn.size -= sizeof (ra_fn.ra[0]);
                return (ra_fn.ra[add->intptr].name);
              }
        }
    }
  
  Dl_info info;
  memset (&info, 0, sizeof (info));
  if (0 != dladdr (func, &info))
    {
      if (info.dli_sname && (func == info.dli_saddr)) /* found some non-null name and address matches */
        {
          void * func_ = dlsym (RTLD_DEFAULT, info.dli_sname); /* try backward resolve. MAC OS X could resolve static functions, but can't make backward resolution */
          if (func_ == func)
            {
              if (new_fn)
                new_fn->name = info.dli_sname;
              return (info.dli_sname);
            }
        }
    }
#endif /* HAVE_LIBDL */
  return (NULL);
}

/**
 * Appends a character to a zero terminated string in a resizable array. On
 * error the string is freed.
 * @param mr_ra_str output string
 * @param c character to append
 * @return number of appended characters or -1 on error
 */
int mr_ra_append_char (mr_rarray_t * mr_ra_str, char c)
{
  if ((0 == mr_ra_str->MR_SIZE) || (NULL == mr_ra_str->data.ptr))
    goto free_mr_ra;

  char * tail = mr_rarray_append (mr_ra_str, sizeof (c));

  if (NULL == tail)
    goto free_mr_ra;

  tail[-1] = c;
  tail[0] = 0;
  return (sizeof (c));

 free_mr_ra:
  if (mr_ra_str->data.ptr)
    MR_FREE (mr_ra_str->data.ptr);
  mr_ra_str->data.ptr = NULL;
  mr_ra_str->MR_SIZE = mr_ra_str->alloc_size = 0;
  return (-1);
}

/**
 * Appends a string to a zero terminated string in a resizable array. On
 * error the output string is freed.
 * @param mr_ra_str output string
 * @param str string to append
 * @return number of appended characters or -1 on error
 */
int mr_ra_append_string (mr_rarray_t * mr_ra_str, char * str)
{
  if ((0 == mr_ra_str->MR_SIZE) || (NULL == mr_ra_str->data.ptr))
    goto free_mr_ra;

  int length = strlen (str);
  char * tail = mr_rarray_append (mr_ra_str, length);

  if (NULL == tail)
    goto free_mr_ra;

  strcpy (&tail[-1], str);
  return (length);

 free_mr_ra:
  if (mr_ra_str->data.ptr)
    MR_FREE (mr_ra_str->data.ptr);
  mr_ra_str->data.ptr = NULL;
  mr_ra_str->MR_SIZE = mr_ra_str->alloc_size = 0;
  return (-1);
}

char mr_esc_char_map[MR_ESC_CHAR_MAP_SIZE] =
  {
    [(unsigned char)'\a'] = (unsigned char)'a',
    [(unsigned char)'\b'] = (unsigned char)'b',
    [(unsigned char)'\t'] = (unsigned char)'t',
    [(unsigned char)'\n'] = (unsigned char)'n',
    [(unsigned char)'\v'] = (unsigned char)'v',
    [(unsigned char)'\f'] = (unsigned char)'f',
    [(unsigned char)'\r'] = (unsigned char)'r',
    [(unsigned char)'\\'] = (unsigned char)'\\',
  };

/*
  The inverse of mr_esc_char_map: the character of an escape sequence for the
  letter after the backslash. It is constant, so loaders in several threads
  do not build it at the same time.
*/
const char mr_unesc_char_map[MR_ESC_CHAR_MAP_SIZE] =
  {
    [(unsigned char)'a'] = '\a',
    [(unsigned char)'b'] = '\b',
    [(unsigned char)'t'] = '\t',
    [(unsigned char)'n'] = '\n',
    [(unsigned char)'v'] = '\v',
    [(unsigned char)'f'] = '\f',
    [(unsigned char)'r'] = '\r',
    [(unsigned char)'\\'] = '\\',
  };

/**
 * Checks for a valid UTF-8 sequence of a character beyond ASCII: no overlong
 * encodings, no surrogates, nothing above U+10FFFF.
 * @param str characters
 * @param length number of available characters
 * @return length of the sequence (2 to 4), or 0 if str does not start with a valid multibyte sequence
 */
size_t
mr_utf8_sequence_length (const char * str, size_t length)
{
  const unsigned char * s = (const unsigned char *)str;
  size_t size, i;
  uint32_t code;

  if ((0 == length) || (s[0] < 0xC2) || (s[0] > 0xF4))
    return (0);
  if (s[0] < 0xE0)
    { size = 2; code = s[0] & 0x1F; }
  else if (s[0] < 0xF0)
    { size = 3; code = s[0] & 0x0F; }
  else
    { size = 4; code = s[0] & 0x07; }

  if (size > length)
    return (0);
  for (i = 1; i < size; ++i)
    {
      if ((s[i] & 0xC0) != 0x80)
        return (0);
      code = (code << 6) | (s[i] & 0x3F);
    }

  if (((3 == size) && (code < 0x800)) || ((4 == size) && (code < 0x10000)) ||
      ((code >= 0xD800) && (code <= 0xDFFF)) || (code > 0x10FFFF))
    return (0);
  return (size);
}

/**
 * Encodes a Unicode code point in UTF-8. A surrogate or a value above
 * U+10FFFF is encoded as the replacement character U+FFFD.
 * @param code code point
 * @param dst receives 1 to 4 bytes
 * @return number of bytes written
 */
size_t
mr_utf8_encode (uint32_t code, char * dst)
{
  unsigned char * d = (unsigned char *)dst;
  if (((code >= 0xD800) && (code <= 0xDFFF)) || (code > 0x10FFFF))
    code = 0xFFFD;

  if (code < 0x80)
    {
      d[0] = code;
      return (1);
    }
  if (code < 0x800)
    {
      d[0] = 0xC0 | (code >> 6);
      d[1] = 0x80 | (code & 0x3F);
      return (2);
    }
  if (code < 0x10000)
    {
      d[0] = 0xE0 | (code >> 12);
      d[1] = 0x80 | ((code >> 6) & 0x3F);
      d[2] = 0x80 | (code & 0x3F);
      return (3);
    }
  d[0] = 0xF0 | (code >> 18);
  d[1] = 0x80 | ((code >> 12) & 0x3F);
  d[2] = 0x80 | ((code >> 6) & 0x3F);
  d[3] = 0x80 | (code & 0x3F);
  return (4);
}

/**
 * Appends characters as a quoted string with escapes.
 * @param mr_ra_str output buffer
 * @param str characters, not necessarily zero terminated
 * @param length number of characters
 * @param char_pattern printf pattern for characters that have no escape and are not printable
 * @param utf8 if true, valid UTF-8 sequences are appended as is, otherwise their bytes are escaped
 * @return number of outputed chars or -1 on error
 */
int mr_ra_printf_quote_chars (mr_rarray_t * mr_ra_str, char * str, size_t length, char * char_pattern, bool utf8)
{
  char * ptr;
  int count = 0;
  
  count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, '"'));
  
  for (ptr = str; ptr < str + length; ++ptr)
    {
      size_t sequence = utf8 ? mr_utf8_sequence_length (ptr, str + length - ptr) : 0;
      if (sequence > 0)
        {
          for ( ; sequence > 1; --sequence)
            count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, *ptr++));
          count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, *ptr));
          continue;
        }

      char mapped = mr_esc_char_map[(unsigned char)*ptr];
      if (*ptr == '"')
        mapped = '"';
      if (mapped)
        {
          count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, '\\'));
          count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, mapped));
        }
      else if (isprint ((unsigned char)*ptr)) /* isprint of a negative char is undefined */
        count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, *ptr));
      else
        count += TRY_CATCH_THROW (mr_ra_printf (mr_ra_str, char_pattern, *(unsigned char *)ptr));
    }
  
  count += TRY_CATCH_THROW (mr_ra_append_char (mr_ra_str, '"'));
  return (count);
}

/**
 * Quote string.
 * @param mr_ra_str output buffer
 * @param str string pointer
 * @param char_pattern printf pattern for characters that have no escape and are not printable
 * @param utf8 if true, valid UTF-8 sequences are appended as is
 * @return number of outputed chars or -1 on error
 */
int mr_ra_printf_quote_string (mr_rarray_t * mr_ra_str, char * str, char * char_pattern, bool utf8)
{
  return (mr_ra_printf_quote_chars (mr_ra_str, str, strlen (str), char_pattern, utf8));
}

/**
 * Appends a char array as a quoted string with escapes. A char array may be
 * filled up to its size without a terminating zero.
 * @param mr_ra_str output buffer
 * @param ptrdes node descriptor of the char array, MR_SIZE is its size
 * @param char_pattern printf pattern for characters that have no escape and are not printable
 * @param utf8 if true, valid UTF-8 sequences are appended as is
 * @return number of outputed chars or -1 on error
 */
int mr_ra_printf_quote_char_array (mr_rarray_t * mr_ra_str, mr_ptrdes_t * ptrdes, char * char_pattern, bool utf8)
{
  return (mr_ra_printf_quote_chars (mr_ra_str, ptrdes->data.ptr, strnlen (ptrdes->data.ptr, ptrdes->MR_SIZE), char_pattern, utf8));
}
