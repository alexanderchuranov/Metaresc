/* -*- C -*- */
/* I hate this bloody country. Smash. */
/* This file is a part of Metaresc project */

#define __USE_GNU
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include <setjmp.h>
#include <ctype.h>
#include <errno.h>

#include <metaresc.h>
#include <mr_save.h>
#include <mr_ic.h>
#include <mr_stringify.h>
#include <mr_hsort.h>
#include <mr_udo_init.h>

#define MR_MODE DESC /* we'll need descriptors of our own types */
#include <mr_protos.h>
#undef MR_MODE

MR_FOREACH (MR_TYPEDEF_DESC_BI,
            MR_BUILTIN_TYPES,
            char *, char*, va_list, void,
            uint8_t, int8_t, uint16_t, int16_t, uint32_t, int32_t, uint64_t, int64_t, mr_uint128_t, mr_int128_t,
            mr_uintmax_t, mr_intmax_t, mr_static_string_t, mr_hash_value_t, mr_offset_t, mr_size_t, size_t, ssize_t,
            string_t, long_int_t, long_long_int_t, uintptr_t, intptr_t, long_double_t,
            complex_float_t, complex_double_t, complex_long_double_t);

/* bool is defined as _Bool. Resolution of previous macro resolves bool into _Bool. Next statement declares "bool" without macro resolution. */
MR_TYPEDEF_DESC (0, bool, MR_TYPE_BOOL) MR_TYPEDEF_END_DESC (0, bool, );

void * mr_calloc (const char * filename, const char * function, int line, size_t count, size_t size) { return (calloc (count, size)); }
void * mr_realloc (const char * filename, const char * function, int line, void * ptr, size_t size) { return (realloc (ptr, size)); }
void mr_free (const char * filename, const char * function, int line, void * ptr) { free (ptr); }

#define MR_INT_TYPES (0 MR_FOREACH (MR_ONE_SHIFT, MR_TYPE_CHAR, MR_TYPE_BOOL, MR_TYPE_INT8, MR_TYPE_UINT8, MR_TYPE_INT16, MR_TYPE_UINT16, MR_TYPE_INT32, MR_TYPE_UINT32, MR_TYPE_INT64, MR_TYPE_UINT64, MR_TYPE_INT128, MR_TYPE_UINT128, MR_TYPE_ENUM))

#define MR_BASIC_TYPES (0 MR_FOREACH (MR_ONE_SHIFT, MR_TYPE_STRING, MR_TYPE_CHAR_ARRAY, MR_TYPE_CHAR, MR_TYPE_BOOL, MR_TYPE_INT8, MR_TYPE_UINT8, MR_TYPE_INT16, MR_TYPE_UINT16, MR_TYPE_INT32, MR_TYPE_UINT32, MR_TYPE_INT64, MR_TYPE_UINT64, MR_TYPE_INT128, MR_TYPE_UINT128, MR_TYPE_FLOAT, MR_TYPE_COMPLEX_FLOAT, MR_TYPE_DOUBLE, MR_TYPE_COMPLEX_DOUBLE, MR_TYPE_LONG_DOUBLE, MR_TYPE_COMPLEX_LONG_DOUBLE))


MR_COMPILETIME_ASSERT (offsetof (mr_fd_t, stype) == 0, "'stype' must be a first field in mr_fd_t for proper serialization of mr_ptrdes_t");
MR_COMPILETIME_ASSERT (offsetof (mr_stype_t, tdp) == 0, "'tdp' must be a first field in mr_stype_t for proper serialization of mr_ptrdes_t");
MR_COMPILETIME_ASSERT (offsetof (mr_td_t, type) == 0, "'type' must be a first field in mr_td_t for proper serialization of mr_ptrdes_t");
MR_COMPILETIME_ASSERT (offsetof (mr_hashed_string_t, str) == 0, "'str' must be a first field in mr_hashed_string_t for proper serialization of mr_ptrdes_t");

/** Metaresc configuration structure */
mr_conf_t mr_conf = {
  .mr_mem = { /**< all memory functions may be replaced on user defined */
    .calloc = mr_calloc, /**< Pointer to calloc function. */
    .realloc = mr_realloc, /**< Pointer to realloc function. */
    .free = mr_free, /**< Pointer to free function. */
  },
  .log_level = MR_LL_ERROR, /**< default log level ERROR */
  .msg_handler = NULL, /**< pointer on user defined message handler */
  .cache_func_resolve = true,
  .type_by_name.ic_type = MR_IC_UNINITIALIZED,
  .enum_by_name.ic_type = MR_IC_UNINITIALIZED,
  .enum_max_length = sizeof ("false"), /**< the literals true and false are parsed as enum names */
  .field_by_name.ic_type = MR_IC_UNINITIALIZED,
  .field_by_name_and_type.ic_type = MR_IC_UNINITIALIZED,
  .output_format = { [0 ... MR_TYPE_LAST - 1] = NULL, },
  .td_list = NULL,
  .dwarf_list = NULL,
};

/**
 * Skips the leading 'struct', 'union' and 'enum' keywords of a type name.
 * @param type type name
 * @return pointer into the same string after the keywords
 */
static char *
mr_skip_keywords (char * type)
{
#define MR_STRUCT_KEYWORD "struct"
#define MR_UNION_KEYWORD "union"
#define MR_ENUM_KEYWORD "enum"
#define MR_ATOMIC_KEYWORD "_Atomic"

  if (strncmp (type, MR_STRUCT_KEYWORD " ", sizeof (MR_STRUCT_KEYWORD)) == 0)
    type += sizeof (MR_STRUCT_KEYWORD);

  if (strncmp (type, MR_UNION_KEYWORD " ", sizeof (MR_UNION_KEYWORD)) == 0)
    type += sizeof (MR_UNION_KEYWORD);

  if (strncmp (type, MR_ENUM_KEYWORD " ", sizeof (MR_ENUM_KEYWORD)) == 0)
    type += sizeof (MR_ENUM_KEYWORD);

  return (type);
}

/**
 * A callback for __builtin_dump_struct that detects the type of the dumped
 * structure. Only the first call carries the type name, so the type name is
 * taken from the format (or from the argument of a "%s" format), keywords
 * are skipped and the name is looked up as a field name. Then the dump is
 * stopped with a longjmp to ctx->_jmp_buf.
 * @param ctx context that receives the type name, NULL if type is unknown
 * @param fmt format string of __builtin_dump_struct
 * @return does not return
 */
int
mr_get_struct_type_name_extra (mr_get_struct_type_name_t * ctx, const char * fmt, ...)
{
  ctx->type_name = NULL;

  if (0 == strcmp (fmt, "%s"))
    {
      va_list args;
      va_start (args, fmt);
      fmt = va_arg (args, char *);
      va_end (args);
    }

  fmt = mr_skip_keywords ((char*)fmt);

  mr_fd_t * fdp = mr_get_any_fd_by_name (fmt, NULL);
  if (NULL == fdp)
    {
      char * tail = strchr ((char*)fmt, ' ');
      if (tail)
        {
          int length = tail - fmt;
          char name[length + 1];
          memcpy (name, fmt, length);
          name[length] = 0;
          fdp = mr_get_any_fd_by_name (name, NULL);
        }
    }

  ctx->type_name = fdp ? fdp->name.str : NULL;
  longjmp (ctx->_jmp_buf, !0);
  return (0);
}

#ifndef HAVE_BUILTIN_DUMP_STRUCT_EXTRA_ARGS
__thread mr_get_struct_type_name_t mr_get_struct_type_name_ctx;

/**
 * A callback for __builtin_dump_struct without extra arguments. Stores the type
 * name in the global mr_get_struct_type_name_ctx.
 * @param fmt format string of __builtin_dump_struct
 * @return does not return, see mr_get_struct_type_name_extra
 */
int
mr_get_struct_type_name (const char * fmt, ...)
{
  return (mr_get_struct_type_name_extra (&mr_get_struct_type_name_ctx, fmt));
}
#else /* HAVE_BUILTIN_DUMP_STRUCT_EXTRA_ARGS */
/**
 * A stub of the callback for compilers where __builtin_dump_struct takes
 * extra arguments and type detection goes through
 * mr_get_struct_type_name_extra.
 * @param fmt format string of __builtin_dump_struct
 * @param value unused
 * @return 0
 */
int
mr_get_struct_type_name (const char * fmt, char * value)
{
  return (0);
}

TYPEDEF_UNION (mr_dump_struct_types_union_t,
               uint8_t _uint8,
               uint16_t _uint16,
               uint32_t _uint32,
               uint64_t _uint64,
               size_t _zu,
               ssize_t _zd,
               float _float,
               double _double,
               long double _long_double,
               signed char _sc,
               unsigned char _uc,
               signed short _ss,
               unsigned short _us,
               signed int _si,
               unsigned int _ui,
               signed long _sl,
               unsigned long _ul,
               signed long long _sll,
               unsigned long long _ull,
               (void *, _ptr),
               (uint8_t, bytes, [sizeof (long double)]),
               );

/**
 * Adds a field descriptor of a structure dumped by __builtin_dump_struct.
 * The type of the field is refined from its dumped value: an int with a value
 * that fits into a byte is a bool.
 * @param ctx context of the structure type detection
 * @param type type name of the field
 * @param name name of the field
 * @param mr_type Metaresc type detected from the format of the field
 * @param value dumped value of the field
 * @return field descriptor or NULL if the field was not added
 */
static mr_fd_t *
mr_dump_struct_type_add_field (mr_dump_struct_type_ctx_t * ctx,
                               char * type,
                               char * name,
                               mr_type_t mr_type,
                               mr_dump_struct_types_union_t * value)
{
  mr_struct_param_t * struct_param = &ctx->tdp->param.struct_param;
  
#if __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error Support for non little endian architectures to be implemented
#endif /* __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__ */

  switch (mr_type)
    {
    case MR_TYPE_INT32:
      if (0 == (value->_uint32 >> __CHAR_BIT__))
        mr_type = MR_TYPE_BOOL;
      break;

    case MR_TYPE_INT8:
    case MR_TYPE_UINT8:
    case MR_TYPE_INT16:
    case MR_TYPE_UINT16:
    case MR_TYPE_UINT32:
    case MR_TYPE_INT64:
    case MR_TYPE_UINT64:
    case MR_TYPE_STRING:
    case MR_TYPE_POINTER:
    case MR_TYPE_LONG_DOUBLE:
      break;

    case MR_TYPE_DOUBLE:
      {
        int i;
        for (i = 0; i < sizeof (double); ++i)
          if ((value->bytes[i] != 0) && (value->bytes[i] != (uint8_t)-1))
            break;
        if (i < sizeof (double))
          {
            mr_type = MR_TYPE_FLOAT;
            value->_float = value->_double;
          }
      }
      break;

    case MR_TYPE_NONE:
      /* offset could be calculated in one shot, but not bit by bit */
      break;

    default:
      return (NULL);
    }

  size_t field_idx = ctx->field_idx++;
  if (field_idx > struct_param->fields_count)
    {
      fprintf (stderr, "Unexpected field index %zd out of allocated %zd fields\n", field_idx, struct_param->fields_count);
      longjmp (ctx->_jmp_buf, !0);
    }
  mr_fd_t * fdp = struct_param->fields[field_idx];

  if (field_idx == struct_param->fields_count)
    {
      if (struct_param->fields_count >= ctx->fields_count)
        {
          fprintf (stderr, "Type '%s' has over %d fields. Recompile Metaresc with a higher MR_PP_DEPTH value' (e.g. ./configure --enable-mr-pp-depth=512)\n", ctx->tdp->type.str, MR_TDP_FIELDS_COUNT);
          longjmp (ctx->_jmp_buf, !0);
        }

      fdp->stype.mr_type = mr_type;
      fdp->stype.type = type;
      fdp->name.str = name;
      fdp->offset = 0;
      if (MR_TYPE_NONE == mr_type)
        fdp->offset = value->_ptr - ctx->struct_ptr;

      ++struct_param->fields_count;
      return (fdp);
    }

  if (!ctx->bitfield_detection && (mr_type != MR_TYPE_NONE))
    fdp->offset = (fdp->offset << 1) | (value->_uint8 & 1);

  return (NULL);
}

/**
 * Handles a non bit-field record of __builtin_dump_struct. Records of nested
 * fields are used to detect the offset of the top level field.
 * @param ctx context of the structure type detection
 * @param args arguments of the record: indent, type, name and value
 * @param fmt format of the record
 */
static void
mr_non_bitfield_detection (mr_dump_struct_type_ctx_t * ctx, va_list args, const char * fmt)
{
#define NON_BITFIELD_FMT "%s%s %s ="
  char * indent = va_arg (args, char *);
  char * type = va_arg (args, char *);
  char * name = va_arg (args, char *);
  int indent_spaces = strlen (indent);

  fmt += sizeof (NON_BITFIELD_FMT) - sizeof ("");

  if (' ' != fmt[0])
    {
      if (2 == indent_spaces)
        {
          ctx->type = type;
          ctx->name = name;
        }
      return;
    }

  bool detect_offset = false;
  if ((indent_spaces > 2) && (ctx->type != NULL) && (ctx->name != NULL))
    {
      type = ctx->type;
      name = ctx->name;
      ctx->type = ctx->name = NULL;
      detect_offset = true;
    }
  else
    detect_offset = (2 == indent_spaces);

  if (!detect_offset)
    return;

  mr_dump_struct_types_union_t value = {};
  mr_type_t mr_type;

#define CASE_(FIELD, MR_TYPE) FIELD = va_arg (args, typeof (0 + (typeof (FIELD))0)); mr_type = MR_TYPE;
#define CASE(FIELD, ...) MR_IF_ELSE (MR_IS_EMPTY (__VA_ARGS__)) \
    (CASE_ (FIELD, MR_TYPE_DETECT (typeof (FIELD))))		\
    (CASE_ (FIELD, __VA_ARGS__))

  ++fmt;
  if (strcmp (fmt, "\"%.32s\"\n") == 0) { CASE (value._ptr, MR_TYPE_STRING) }
  else if (strcmp (fmt, "*%p\n") == 0) { CASE (value._ptr, MR_TYPE_NONE) }
  else if (strcmp (fmt, "%p\n") == 0) { CASE (value._ptr, MR_TYPE_POINTER) }
  else if (strcmp (fmt, "%c\n") == 0) { CASE (value._uc) }
  else if (strcmp (fmt, "%hhd\n") == 0) { CASE (value._sc) }
  else if (strcmp (fmt, "%hhu\n") == 0) { CASE (value._uc) }
  else if (strcmp (fmt, "%hd\n") == 0) { CASE (value._ss) }
  else if (strcmp (fmt, "%hu\n") == 0) { CASE (value._us) }
  else if (strcmp (fmt, "%d\n") == 0) { CASE (value._si) }
  else if (strcmp (fmt, "%u\n") == 0) { CASE (value._ui) }
  else if (strcmp (fmt, "%ld\n") == 0) { CASE (value._sl) }
  else if (strcmp (fmt, "%lu\n") == 0) { CASE (value._ul) }
  else if (strcmp (fmt, "%lld\n") == 0) { CASE (value._sll) }
  else if (strcmp (fmt, "%llu\n") == 0) { CASE (value._ull) }
  else if (strcmp (fmt, "%zd\n") == 0) { CASE (value._zd) }
  else if (strcmp (fmt, "%zu\n") == 0) { CASE (value._zu) }
  else if (strcmp (fmt, "%f\n") == 0) { CASE (value._double) }
  else if (strcmp (fmt, "%Lf\n") == 0) { CASE (value._long_double); }
  else
    {
      fprintf (stderr, "Unknown qualifier '%s'\n", fmt);
      return;
    }

  mr_fd_t * fdp = mr_dump_struct_type_add_field (ctx, type, name, mr_type, &value);
  if (NULL == fdp)
    return;

  static mr_type_class_t tc[MR_TYPE_LAST] =
    {
      [MR_TYPE_NONE] = MR_POINTER_TYPE_CLASS,
      [MR_TYPE_STRING] = MR_POINTER_TYPE_CLASS,
      [MR_TYPE_CHAR_ARRAY] = MR_ARRAY_TYPE_CLASS,
      [MR_TYPE_CHAR] = MR_CHAR_TYPE_CLASS,
      [MR_TYPE_VOID] = MR_VOID_TYPE_CLASS,
      [MR_TYPE_BOOL] = MR_BOOLEAN_TYPE_CLASS,
      [MR_TYPE_INT8] = MR_INTEGER_TYPE_CLASS,
      [MR_TYPE_UINT8] = MR_INTEGER_TYPE_CLASS,
      [MR_TYPE_INT16] = MR_INTEGER_TYPE_CLASS,
      [MR_TYPE_UINT16] = MR_INTEGER_TYPE_CLASS,
      [MR_TYPE_INT32] = MR_INTEGER_TYPE_CLASS,
      [MR_TYPE_UINT32] = MR_INTEGER_TYPE_CLASS,
      [MR_TYPE_INT64] = MR_INTEGER_TYPE_CLASS,
      [MR_TYPE_UINT64] = MR_INTEGER_TYPE_CLASS,
      [MR_TYPE_INT128] = MR_INTEGER_TYPE_CLASS,
      [MR_TYPE_UINT128] = MR_INTEGER_TYPE_CLASS,
      [MR_TYPE_FLOAT] = MR_REAL_TYPE_CLASS,
      [MR_TYPE_COMPLEX_FLOAT] = MR_COMPLEX_TYPE_CLASS,
      [MR_TYPE_DOUBLE] = MR_REAL_TYPE_CLASS,
      [MR_TYPE_COMPLEX_DOUBLE] = MR_COMPLEX_TYPE_CLASS,
      [MR_TYPE_LONG_DOUBLE] = MR_REAL_TYPE_CLASS,
      [MR_TYPE_COMPLEX_LONG_DOUBLE] = MR_COMPLEX_TYPE_CLASS,
      [MR_TYPE_STRUCT] = MR_RECORD_TYPE_CLASS,
      [MR_TYPE_ENUM] = MR_INTEGER_TYPE_CLASS,
      [MR_TYPE_FUNC_TYPE] = MR_FUNCTION_TYPE_CLASS,
      [MR_TYPE_FUNC] = MR_FUNCTION_TYPE_CLASS,
      [MR_TYPE_BITFIELD] = MR_INTEGER_TYPE_CLASS,
      [MR_TYPE_ARRAY] = MR_ARRAY_TYPE_CLASS,
      [MR_TYPE_POINTER] = MR_POINTER_TYPE_CLASS,
      [MR_TYPE_UNION] = MR_UNION_TYPE_CLASS,
      [MR_TYPE_ANON_UNION] = MR_UNION_TYPE_CLASS,
      [MR_TYPE_NAMED_ANON_UNION] = MR_UNION_TYPE_CLASS,
      [MR_TYPE_END_ANON_UNION] = MR_UNION_TYPE_CLASS,
    };

  if (2 == indent_spaces)
    {
      if (strncmp (type, MR_ATOMIC_KEYWORD, sizeof (MR_ATOMIC_KEYWORD) - sizeof ("")) != 0)
        fdp->stype.mr_type_class = tc[fdp->stype.mr_type];
    }
  else
    {
      fdp->stype.mr_type = MR_TYPE_NONE;
      fdp->stype.mr_type_class = MR_RECORD_TYPE_CLASS;
    }
}

/**
 * Handles a bit-field record of __builtin_dump_struct and stores the width of
 * the bit-field. Jumps out of the dump through ctx->_jmp_buf on an
 * unexpected field index or too many fields.
 * @param ctx context of the structure type detection
 * @param args arguments of the record: indent, type, name, width and value
 */
static void
mr_bitfield_detection (mr_dump_struct_type_ctx_t * ctx, va_list args)
{
#define BITFIELD_FMT "%s%s %s : %zu = %"
  char * indent = va_arg (args, char *);
  char * type = va_arg (args, char *);
  char * name = va_arg (args, char *);
  size_t width = va_arg (args, size_t);
  int value = va_arg (args, int);
  int indent_spaces = strlen (indent);

  if (2 != indent_spaces)
    return;

  mr_struct_param_t * struct_param = &ctx->tdp->param.struct_param;
  size_t field_idx = ctx->field_idx++;
  if (field_idx > struct_param->fields_count)
    {
      fprintf (stderr, "Unexpected field index %zd out of allocated %zd fields\n", field_idx, struct_param->fields_count);
      longjmp (ctx->_jmp_buf, !0);
    }
  mr_fd_t * fdp = struct_param->fields[field_idx];

  if (field_idx == struct_param->fields_count)
    {
      if (struct_param->fields_count >= ctx->fields_count)
        {
          fprintf (stderr, "Type '%s' has over %d fields. Recompile Metaresc with a higher MR_PP_DEPTH value' (e.g. ./configure --enable-mr-pp-depth=512)\n", ctx->tdp->type.str, MR_TDP_FIELDS_COUNT);
          longjmp (ctx->_jmp_buf, !0);
        }
      fdp->stype.mr_type = MR_TYPE_BITFIELD;
      fdp->stype.type = type;
      fdp->name.str = name;
      fdp->bitfield_param.width = width;
      fdp->bitfield_param.initialized = true;

      ++struct_param->fields_count;
      return;
    }

  if (ctx->bitfield_detection)
    fdp->bitfield_param.shift = (fdp->bitfield_param.shift << 1) | (value & 1);
  else
    fdp->offset = (fdp->offset << 1) | (value & 1);
}

/**
 * A callback for __builtin_dump_struct that dispatches the dumped records to
 * the handlers of plain fields and bit-fields.
 * @param ctx context of the structure type detection
 * @param fmt format of the record
 * @return 0 to continue the dump
 */
static int
mr_fields_detection (mr_dump_struct_type_ctx_t * ctx, const char * fmt, ...)
{
  va_list args;
  va_start (args, fmt);

  if (strncmp (fmt, NON_BITFIELD_FMT, sizeof (NON_BITFIELD_FMT) - sizeof ("")) == 0)
    mr_non_bitfield_detection (ctx, args, fmt);
  else if (strncmp (fmt, BITFIELD_FMT, sizeof (BITFIELD_FMT) - sizeof ("")) == 0)
    mr_bitfield_detection (ctx, args);

  va_end (args);
  return (0);
}

/**
 * Detects anonymous unions in a structure from fields that share an offset.
 * A group of fields with the same offset and more than one non-zero field
 * is wrapped with a spare anonymous union descriptor and an end marker.
 * @param struct_param fields of the structure
 * @param fields_count number of allocated field descriptors
 * @param anon_union_count number of spare anonymous union descriptors
 */
static void mr_detect_anon_unions (mr_struct_param_t * struct_param, int fields_count, int anon_union_count)
{
  if (struct_param->fields_count == 0)
    return;

  int i;
  int same_offset_cnt = 1;
  int non_zero_cnt = (strstr (struct_param->fields[0]->stype.type, "[0]") == NULL) ? 1 : 0;
  int anon_union_fd_idx = fields_count;

  fields_count -= struct_param->fields_count; /* calculate number of unallocated field descriptors */
  for (i = 1; i <= struct_param->fields_count; ++i)
    {
      bool non_zero = true;
      if (struct_param->fields[i] != NULL)
        non_zero = (strstr (struct_param->fields[i]->stype.type, "[0]") == NULL); /* detect zero-size arrays */

      if ((struct_param->fields[i] != NULL) && (struct_param->fields[i]->offset == struct_param->fields[i - 1]->offset))
        {
          ++same_offset_cnt;
          if (non_zero && (struct_param->fields[i]->stype.mr_type != MR_TYPE_BITFIELD))
            ++non_zero_cnt;
        }
      else
        {
          if ((same_offset_cnt > 1) && (non_zero_cnt > 1))
            {
              if ((anon_union_count == 0) || (fields_count == 0))
                {
                  fprintf (stderr, "Too many anonynous unions. Define MR_TDP_FIELDS_COUNT (%d/%d) and MR_ANON_UNION_FD_COUNT (%d/%d) to higher values.\n",
                           fields_count, MR_TDP_FIELDS_COUNT, anon_union_count, MR_ANON_UNION_FD_COUNT);
                  return;
                }
              else
                {
                  int idx = i - same_offset_cnt;
                  mr_fd_t * trailing_fd = struct_param->fields[struct_param->fields_count + 1];
                  trailing_fd->stype.mr_type = MR_TYPE_END_ANON_UNION;

                  memmove (&struct_param->fields[i + 1], &struct_param->fields[i], (++struct_param->fields_count - i) * sizeof (struct_param->fields[0]));
                  struct_param->fields[i] = trailing_fd;
                  memmove (&struct_param->fields[idx + 1], &struct_param->fields[idx], (++struct_param->fields_count - idx) * sizeof (struct_param->fields[0]));
                  struct_param->fields[idx] = struct_param->fields[++anon_union_fd_idx];

                  --anon_union_count;
                  --fields_count;
                  i += 2;
                }
            }
          same_offset_cnt = 1;
          non_zero_cnt = non_zero ? 1 : 0;
        }
    }
}

/**
 * Builds a type descriptor of a structure from the output of
 * __builtin_dump_struct. The first pass allocates field descriptors, next
 * passes fill the structure with bit patterns to detect the offsets of
 * fields, and the last pass detects bit-fields. Finally anonymous unions are
 * detected and the type is registered.
 * @param mr_dump_struct function that calls __builtin_dump_struct with a given callback
 * @param tdp type descriptor to fill
 * @param fields_count maximum number of fields
 * @param anon_union_count maximum number of anonymous unions
 */
void
mr_dump_struct_add_type (void (*mr_dump_struct) (void * value,
                                                 int (*callback) (mr_dump_struct_type_ctx_t * ctx, const char * fmt, ...),
                                                 mr_dump_struct_type_ctx_t * ctx),
                         mr_td_t * tdp, int fields_count, int anon_union_count)
{
  mr_struct_param_t * struct_param = &tdp->param.struct_param;
  mr_dump_struct_type_ctx_t dst_ctx = {};
  uint8_t value[tdp->size];
  size_t block_size, i;

  dst_ctx.fields_count = fields_count;
  dst_ctx.struct_ptr = value;
  dst_ctx.tdp = tdp;

  /* on a first pass we allocate descriptors for all fields. Entire structure should be set to non-zero value to distinguish integere fields from booleans. */
  memset (value, -1, tdp->size);
  dst_ctx.field_idx = 0;
  if (0 == setjmp (dst_ctx._jmp_buf))
    mr_dump_struct (value, mr_fields_detection, &dst_ctx);

  /* on next passes we will fill non-zero values to addresses with i-th bit set in the offset. First iteration fills non-zeros to offsets with highest set bit */
  if (tdp->size > 1)
    for (block_size = UINT64_C (1) << (sizeof (long long) * __CHAR_BIT__ - __builtin_clzll (tdp->size - 1) - 1);
         block_size != 0;
         block_size >>= 1)
      {
        uint8_t * ptr, * last_block = &value[tdp->size - block_size];
        i = 0;
        for (ptr = value; ptr <= last_block; ptr += block_size)
          memset (ptr, -(i++ & 1), block_size);
        memset (ptr, -(i++ & 1), tdp->size & (block_size - 1));
        dst_ctx.field_idx = 0;
        if (0 == setjmp (dst_ctx._jmp_buf))
          mr_dump_struct (value, mr_fields_detection, &dst_ctx);
      }

  /* Finally we need to find starting offset for bitfields within first byte. */
  dst_ctx.bitfield_detection = true;
  uint8_t pattern[] = {0b11110000, 0b11001100, 0b10101010};
  for (i = 0; i < sizeof (pattern) / sizeof (pattern[0]); ++i)
    {
      memset (value, pattern[i], tdp->size);
      dst_ctx.field_idx = 0;
      if (0 == setjmp (dst_ctx._jmp_buf))
        mr_dump_struct (value, mr_fields_detection, &dst_ctx);
    }
  /* Here we set a trailing NULL fields descriptor */
  struct_param->fields[fields_count] = struct_param->fields[struct_param->fields_count];
  struct_param->fields[struct_param->fields_count] = NULL;
  /* Heuristic to detect anonymous unions within structures */
  if (tdp->mr_type == MR_TYPE_STRUCT)
    mr_detect_anon_unions (struct_param, fields_count, anon_union_count);
  mr_add_type (tdp);
}
#endif /* HAVE_BUILTIN_DUMP_STRUCT_EXTRA_ARGS */

/**
 * Frees the field lookup tables of a structure type and the union override
 * tables of its fields. A visitor for mr_ic_foreach over the registered types.
 * @param key type descriptor
 * @param context unused
 * @return MR_SUCCESS
 */
static mr_status_t
mr_conf_cleanup_visitor (mr_ptr_t key, void * context)
{
  mr_td_t * tdp = key.ptr;
  if (!((MR_STRUCT_TYPES >> tdp->mr_type) & 1))
    return (MR_SUCCESS);

  mr_ic_free (&tdp->param.struct_param.field_by_name);

  int i;
  for (i = 0; i < tdp->param.struct_param.fields_count; ++i)
    {
      mr_fd_t * fdp = tdp->param.struct_param.fields[i];
      if ((MR_UNION_TYPES >> fdp->mr_type_base) & 1)
        mr_ic_free (&fdp->union_param);
    }
  
  return (MR_SUCCESS);
}

/**
 * Memory cleanp handler.
 */
static void __attribute__((destructor))
mr_cleanup (void)
{
  mr_ic_foreach (&mr_conf.type_by_name, mr_conf_cleanup_visitor, NULL);
  mr_ic_free (&mr_conf.var_types);
  mr_ic_free (&mr_conf.enum_by_name);
  mr_ic_free (&mr_conf.type_by_name);
  mr_ic_free (&mr_conf.field_by_name);
  mr_ic_free (&mr_conf.field_by_name_and_type);
#ifdef HAVE_LIBXML2
  xmlCleanupParser ();
#endif /* HAVE_LIBXML2 */
}

/**
 * Allocate new string and copy first 'size' chars from str.
 * For compilers without GNU extension
 *
 * @param str string to duplicate
 * @param size size to duplicate
 * @return A pointer on newly allocated string
 */
char *
mr_strndup (const char * str, size_t size)
{
  char * _str = (char*)str;
  typeof (size) _size;

  for (_size = 0; (_size < size) && *_str++; ++_size);
  _str = MR_CALLOC (_size + 1, sizeof (*_str));
  if (NULL == _str)
    {
      MR_MESSAGE (MR_LL_FATAL, MR_MESSAGE_OUT_OF_MEMORY);
      return (NULL);
    }
  memcpy (_str, str, _size);
  _str[_size] = 0;
  return (_str);
}

/**
 * Duplicates a string with MR_CALLOC.
 * @param str string to duplicate
 * @return newly allocated copy or NULL if out of memory
 */
char *
mr_strdup (const char * str)
{
  int _size = strlen (str) + 1;
  char * _str = MR_CALLOC (_size, sizeof (*_str));
  if (NULL == _str)
    {
      MR_MESSAGE (MR_LL_FATAL, MR_MESSAGE_OUT_OF_MEMORY);
      return (NULL);
    }
  memcpy (_str, str, _size);
  return (_str);
}

/**
 * Extract bits of bit-field, extend sign bits if needed.
 * @param ptrdes pointer descriptor
 * @param value pointer on variable for bit-field value
 * @return status 
 */
mr_status_t
mr_save_bitfield_value (mr_ptrdes_t * ptrdes, mr_uintmax_t * value)
{
  int i;
  int shift = ptrdes->fdp->bitfield_param.shift;
  int width = ptrdes->fdp->bitfield_param.width;
  uint8_t * ptr = ptrdes->data.ptr;

  /* a bit-field without bits has no value, and masks below would shift by -1 */
  if (0 == width)
    {
      *value = 0;
      return (MR_SUCCESS);
    }

  typeof (*value) _value = *ptr++ >> shift;

  for (i = __CHAR_BIT__ - shift; i < width; i += __CHAR_BIT__)
    _value |= ((typeof (*value))*ptr++) << i;
  _value &= (((typeof (*value))2) << (width - 1)) - 1;

  mr_type_t mr_type = ptrdes->mr_type_aux;
  if ((MR_TYPE_ENUM == mr_type) && (ptrdes->fdp != NULL) && (ptrdes->fdp->stype.tdp != NULL))
    mr_type = ptrdes->fdp->stype.tdp->param.enum_param.mr_type_effective;

#define MR_SIGNED_INT_TYPES (0 MR_FOREACH (MR_ONE_SHIFT, MR_TYPE_INT8, MR_TYPE_INT16, MR_TYPE_INT32, MR_TYPE_INT64, MR_TYPE_INT128))

  /* extend sign bit */
  if ((MR_SIGNED_INT_TYPES >> mr_type) & 1)
    if ((_value >> (width - 1)) & 1)
      _value |= ~((((typeof (*value))2) << (width - 1)) - 1);

  *value = _value;
  return (MR_SUCCESS);
}

/**
 * Saves bit-field into memory
 * @param ptrdes pointer descriptor
 * @param value pointer on a memory for a bit-field store
 * @return status
 */
mr_status_t
mr_load_bitfield_value (mr_ptrdes_t * ptrdes, mr_uintmax_t * value)
{
  int i;
  int shift = ptrdes->fdp->bitfield_param.shift;
  int width = ptrdes->fdp->bitfield_param.width;
  uint8_t * ptr = ptrdes->data.ptr;

  /* a bit-field without bits stores nothing, and masks below would shift by -1 */
  if (0 == width)
    return (MR_SUCCESS);

  typeof (*value) _value = *value;

  _value &= (((typeof (*value))2) << (width - 1)) - 1;
  if (shift + width >= __CHAR_BIT__)
    *ptr &= ((1 << shift) - 1);
  else
    *ptr &= ~((1 << (shift + width)) - 1) | ((1 << shift) - 1);
  *ptr++ |= _value << shift;
  for (i = __CHAR_BIT__ - shift; i < width; i += __CHAR_BIT__)
    if (width - i >= __CHAR_BIT__)
      *ptr++ = _value >> i;
    else
      {
        *ptr &= ~((1 << (width - i)) - 1);
        *ptr++ |= _value >> i;
      }
  return (MR_SUCCESS);
}

/**
 * Rarray memory allocation/reallocation
 * @param rarray a pointer on resizable array
 * @param size size of array elements
 * @return Pointer on a new element of rarray
 */
void *
mr_rarray_allocate_element (void ** data, ssize_t * size, ssize_t * alloc_size, ssize_t element_size)
{
  if ((NULL == data) || (NULL == size) || (NULL == alloc_size) ||
      (*size < 0) || (element_size < 0))
    return (NULL);
  
  char * _data = *data;
  typeof (*size) _size = *size;
  typeof (*size) new_size = _size + element_size;
  if (new_size > *alloc_size)
    {
      ssize_t realloc_size = new_size * 2;
      if (realloc_size < new_size)
        realloc_size = new_size;
      _data = MR_REALLOC (_data, realloc_size);
      if (NULL == _data)
        {
          MR_MESSAGE (MR_LL_FATAL, MR_MESSAGE_OUT_OF_MEMORY);
          return (NULL);
        }
      *alloc_size = realloc_size;
      *data = _data;
    }
  *size = new_size;
  return (&_data[_size]);
}

/**
 * Appends an element to a resizable array.
 * @param rarray resizable array
 * @param size size of the element
 * @return pointer on the new element or NULL if out of memory
 */
void *
mr_rarray_append (mr_rarray_t * rarray, ssize_t size)
{
  return (mr_rarray_allocate_element (&rarray->data.ptr, &rarray->MR_SIZE, &rarray->alloc_size, size));
}

/**
 * Allocate element for pointer descriptor in resizable array.
 * @param ptrs resizable array with pointers on already saved structures
 * @return Index of pointer in the list or MR_NULL_IDX in case of memory operation error.
 * On higher level we need index because array is always reallocating and
 * pointer on element is changing (index remains constant).
 */
mr_idx_t
mr_add_ptr_to_list (mr_ra_ptrdes_t * ptrs)
{
  mr_ptrdes_t * ptrdes = mr_rarray_allocate_element ((void*)&ptrs->ra, &ptrs->size, &ptrs->alloc_size, sizeof (ptrs->ra[0]));
  if (NULL == ptrdes)
    return (MR_NULL_IDX);
  memset (ptrdes, 0, sizeof (*ptrdes));
  return (ptrs->size / sizeof (ptrs->ra[0]) - 1);
}

/**
 * Finds the last child of a node. The last added node and its ancestors are
 * checked first, as children are usually appended to the latest parent.
 * Otherwise the list of children is walked. The result is cached in
 * ptrs->last_child.
 * @param ptrs array with node descriptors
 * @param parent index of the parent node
 * @return index of the last child or MR_NULL_IDX if the node has no children
 */
mr_idx_t
mr_last_child_for_parent (mr_ra_ptrdes_t * ptrs, mr_idx_t parent)
{
  if (MR_NULL_IDX == parent)
    return (MR_NULL_IDX);

  mr_idx_t last_child = ptrs->last_child;
  mr_ptrdes_t * ra = ptrs->ra;
  if (MR_NULL_IDX == ra[parent].first_child)
    return (MR_NULL_IDX);

  while ((last_child != MR_NULL_IDX) && (ra[last_child].parent != parent))
    last_child = ra[last_child].parent;

  if (MR_NULL_IDX == last_child)
    for (last_child = ra[parent].first_child; ra[last_child].next != MR_NULL_IDX; last_child = ra[last_child].next);

  ptrs->last_child = last_child;
  return (last_child);
}

/**
 * Setup referencies between parent and child node in serialization tree
 * @param parent index of parent node
 * @param child index of child node
 * @param ptrs resizable array with pointers descriptors
 */
void
mr_add_child (mr_ra_ptrdes_t * ptrs, mr_idx_t parent, mr_idx_t child)
{
  mr_ptrdes_t * ra = ptrs->ra;
  mr_idx_t last_child = mr_last_child_for_parent (ptrs, parent);

  ptrs->last_child = child;
  ra[child].parent = parent;
  if (MR_NULL_IDX == parent)
    return;

  if (MR_NULL_IDX == ra[parent].first_child)
    ra[parent].first_child = child;
  else if (last_child != MR_NULL_IDX)
    ra[last_child].next = child;
}

/**
 * Returns the hash of a string and caches it in the hashed string.
 * @param x hashed string
 * @return hash value of the string
 */
mr_hash_value_t
mr_hashed_string_get_hash (const mr_hashed_string_t * x)
{
  mr_hashed_string_t * x_ = (mr_hashed_string_t*)x;
  if (0 == x_->hash_value)
    x_->hash_value = mr_hash_str (x_->str);
  return (x_->hash_value);
}

/**
 * Comparator for mr_hashed_string_t
 * @param x pointer on one mr_hashed_string_t
 * @param y pointer on another mr_hashed_string_t
 * @return comparation sign
 */
int
mr_hashed_string_cmp (const mr_hashed_string_t * x, const mr_hashed_string_t * y)
{
  mr_hash_value_t x_hash_value = mr_hashed_string_get_hash (x);
  mr_hash_value_t y_hash_value = mr_hashed_string_get_hash (y);
  int diff = (x_hash_value > y_hash_value) - (x_hash_value < y_hash_value);
  if (diff)
    return (diff);
  
  if (x->str == y->str)
    return (0);
  
  if (NULL == x->str)
    return (-1);
  if (NULL == y->str)
    return (1);
  
  return (strcmp (x->str, y->str));
}

/**
 * Hash function for a lookup of fields by name and type.
 * @param x field descriptor
 * @param context unused
 * @return sum of the hashes of the field name and its type name
 */
mr_hash_value_t
mr_fd_name_and_type_get_hash (mr_ptr_t x, const void * context)
{
  mr_fd_t * x_ = x.ptr;
  return (mr_hashed_string_get_hash (&x_->name) + mr_hashed_string_get_hash (&x_->stype.tdp->type));
}

/**
 * Compares field descriptors by name and then by the name of their type.
 * @param x field descriptor
 * @param y another field descriptor
 * @param context unused
 * @return comparation sign
 */
int
mr_fd_name_and_type_cmp (const mr_ptr_t x, const mr_ptr_t y, const void * context)
{
  const mr_fd_t * x_ = x.ptr;
  const mr_fd_t * y_ = y.ptr;
  int cmp = mr_hashed_string_cmp (&x_->name, &y_->name);
  if (cmp)
    return (cmp);
  return (mr_hashed_string_cmp (&x_->stype.tdp->type, &y_->stype.tdp->type));
}

/**
 * Hash function for a lookup of fields by name.
 * @param x field descriptor
 * @param context unused
 * @return hash value of the field name
 */
mr_hash_value_t
mr_fd_name_get_hash (mr_ptr_t x, const void * context)
{
  mr_fd_t * x_ = x.ptr;
  return (mr_hashed_string_get_hash (&x_->name));
}

/**
 * Hash function for a lookup of enum values by name.
 * @param x enum value descriptor
 * @param context unused
 * @return hash value of the enum value name
 */
mr_hash_value_t
mr_ed_name_get_hash (mr_ptr_t x, const void * context)
{
  mr_ed_t * x_ = x.ptr;
  return (mr_hashed_string_get_hash (&x_->name));
}

/**
 * Comparator for mr_fd_t by name field
 * @param x pointer on one mr_fd_t
 * @param y pointer on another mr_fd_t
 * @return comparation sign
 */
int
mr_fd_name_cmp (const mr_ptr_t x, const mr_ptr_t y, const void * context)
{
  const mr_fd_t * x_ = x.ptr;
  const mr_fd_t * y_ = y.ptr;
  return (mr_hashed_string_cmp (&x_->name, &y_->name));
}

/**
 * Compares enum value descriptors by name.
 * @param x enum value descriptor
 * @param y another enum value descriptor
 * @param context unused
 * @return comparation sign
 */
int
mr_ed_name_cmp (const mr_ptr_t x, const mr_ptr_t y, const void * context)
{
  const mr_ed_t * x_ = x.ptr;
  const mr_ed_t * y_ = y.ptr;
  return (mr_hashed_string_cmp (&x_->name, &y_->name));
}

/**
 * Comparator for mr_fd_t by offset field
 * @param x pointer on one mr_fd_t
 * @param y pointer on another mr_fd_t
 * @return comparation sign
 */
int
mr_fd_offset_cmp (const mr_ptr_t x, const mr_ptr_t y, const void * context)
{
  const mr_fd_t * x_ = x.ptr;
  const mr_fd_t * y_ = y.ptr;
  return ((x_->offset > y_->offset) - (x_->offset < y_->offset));
}

/**
 * Compares pointers on field descriptors for sorting by offset. Bit-fields at
 * the same offset are ordered by shift and width, other fields by size.
 * @param x pointer on a field descriptor pointer
 * @param y pointer on another field descriptor pointer
 * @param context unused
 * @return comparation sign
 */
int
mr_fd_offset_cmp_sorting (const mr_ptr_t x, const mr_ptr_t y, const void * context)
{
  const mr_fd_t ** x_ = x.ptr;
  const mr_fd_t ** y_ = y.ptr;
  const mr_fd_t * x_fdp = *x_;
  const mr_fd_t * y_fdp = *y_;
  
  int diff = ((x_fdp->offset > y_fdp->offset) - (x_fdp->offset < y_fdp->offset));
  if (diff)
    return (diff);

  if ((x_fdp->stype.mr_type == MR_TYPE_BITFIELD) && (y_fdp->stype.mr_type == MR_TYPE_BITFIELD))
    {
      diff = ((x_fdp->bitfield_param.shift > y_fdp->bitfield_param.shift) -
              (x_fdp->bitfield_param.shift < y_fdp->bitfield_param.shift));
      if (diff)
        return (diff);

      diff = ((x_fdp->bitfield_param.width > y_fdp->bitfield_param.width) -
              (x_fdp->bitfield_param.width < y_fdp->bitfield_param.width));
      if (diff)
        return (diff);
    }

  diff = ((x_fdp->stype.size > y_fdp->stype.size) - (x_fdp->stype.size < y_fdp->stype.size));
  if (diff)
    return (diff);

  return (0);
}

/**
 * Hash function for a lookup of types by name.
 * @param x type descriptor
 * @param context unused
 * @return hash value of the type name
 */
mr_hash_value_t
mr_td_name_get_hash (mr_ptr_t x, const void * context)
{
  mr_td_t * x_ = x.ptr;
  return (mr_hashed_string_get_hash (&x_->type));
}

/**
 * Comparator for mr_td_t
 * @param a pointer on one mr_td_t
 * @param b pointer on another mr_td_t
 * @return comparation sign
 */
int
mr_td_name_cmp (const mr_ptr_t x, const mr_ptr_t y, const void * context)
{
  const mr_td_t * x_ = x.ptr;
  const mr_td_t * y_ = y.ptr;
  return (mr_hashed_string_cmp (&x_->type, &y_->type));
}

/**
 * Type descriptor lookup function. Lookup by type name.
 * @param type stringified type name
 * @return pointer on type descriptor
 */
mr_td_t *
mr_get_td_by_name_internal (const char * type)
{
  mr_hashed_string_t hashed_type = { .str = (char*)type, .hash_value = mr_hash_str (type), };
  uintptr_t key = (uintptr_t)&hashed_type - offsetof (mr_td_t, type);
  mr_ptr_t * result = mr_ic_find (&mr_conf.type_by_name, key);
  return (result ? result->ptr : NULL);
}

/**
 * Finds a type descriptor by name. Initializes the library on the first call.
 * @param type type name
 * @return type descriptor or NULL if the type is unknown
 */
mr_td_t *
mr_get_td_by_name (char * type)
{
  mr_conf_init ();
  return (mr_get_td_by_name_internal (type));
}

static void mr_init_struct (mr_td_t * tdp); /* recursive call */
/**
 * Preprocessign of a new type. Anonymous unions should be extracted into new independant types.
 * @param tdp pointer on a new type descriptor
 * @return status
 */
static mr_status_t
mr_anon_unions_extract (mr_td_t * tdp)
{
  int count = tdp->param.struct_param.fields_count;
  int i, j;

  for (i = 0; i < count; ++i)
    {
      mr_fd_t * fdp = tdp->param.struct_param.fields[i];
      if ((MR_TYPE_ANON_UNION == fdp->stype.mr_type) || (MR_TYPE_NAMED_ANON_UNION == fdp->stype.mr_type))
        {
          mr_td_t * tdp_ = fdp->res.ptr; /* statically allocated memory for new type descriptor */
          mr_fd_t ** first = &tdp->param.struct_param.fields[i + 1];
          mr_fd_t * last;
          int opened = 1;

          for (j = i + 1; j < count; ++j)
            {
              mr_fd_t * fdp_ = tdp->param.struct_param.fields[j];
              if ((MR_TYPE_ANON_UNION == fdp_->stype.mr_type) ||
                  (MR_TYPE_NAMED_ANON_UNION == fdp_->stype.mr_type))
                ++opened;
              if (MR_TYPE_END_ANON_UNION == fdp_->stype.mr_type)
                if (0 == --opened)
                  break;
            }
          if (j >= count)
            return (MR_FAILURE);

          int fields_count = j - i; /* additional trailing element with mr_type = MR_TYPE_LAST */
          mr_fd_t * fields[fields_count];
          /*
            0  1  2  3  4  5  6  7  8
            F1 AH U1 U2 AE F2 F3 F4 T
            i = 1
            j = 4
            first = 2
            fields_count = 3
            count = 8
          */
          memcpy (fields, first, fields_count * sizeof (first[0]));
          memmove (first, &first[fields_count], (count - j) * sizeof (first[0])); /* blocks overlap possible */
          memcpy (&first[count - j], fields, fields_count * sizeof (first[0]));

          tdp_->size = 0;
          for (j = 0; j < fields_count - 1; ++j)
            {
              /* offset of union memebers may differ from offset of anonymous union place holder */
              if (fields[j]->offset != 0) /* MR_VOID and MR_END_ANON_UNION has zero offset */
                fdp->offset = fields[j]->offset;
              /*
                We need to reset offset of all fields to zero, but offset for bitfields within
                anonymous unions will be calculated later at library init stage. To consolidate this
                logic in one place we will not do it right now and will relay on initialization code.

                fields[j]->offset = 0;

                The same applies to calculation of anonymous union size. At this stage sizes of
                union memebers might be unknow and set to zero (MR_ADD_TYPES macro case). We need to
                detect fields sizes first and set size of anonymous union to maximum of those values.

                if (tdp_->size < fields[j]->stype.size)
		tdp_->size = fields[j]->stype.size;
              */
            }

          last = tdp->param.struct_param.fields[count];
          tdp->param.struct_param.fields[count] = NULL;
          tdp_->mr_type = fdp->stype.mr_type; /* MR_TYPE_ANON_UNION or MR_TYPE_NAMED_ANON_UNION */
          tdp_->td_producer = MR_TDP_ANON_UNION;

          size_t buffer_size = strlen (tdp_->type.str) + 1;
          snprintf (tdp_->type.str, buffer_size, MR_ANONYMOUS_FIELD_TYPE_TEMPLATE, tdp->type.str, i);
          tdp_->type.hash_value = mr_hash_str (tdp_->type.str);

          /* set name of anonymous union to temporary templatized name */
          if (0 == fdp->name.str[0])
            snprintf (fdp->name.str, buffer_size, MR_ANONYMOUS_FIELD_NAME_TEMPLATE, tdp->type.str, i);
          fdp->name.hash_value = mr_hash_str (fdp->name.str);

          tdp_->param.struct_param.fields = &tdp->param.struct_param.fields[count - fields_count + 1];

          fdp->meta = last->meta; /* copy meta from MR_END_ANON_UNION record */
          fdp->res = last->res;
          fdp->res_type = last->res_type;
          fdp->MR_SIZE = last->MR_SIZE;
          tdp->param.struct_param.fields_count -= fields_count;
          count -= fields_count;
          fdp->stype.type = tdp_->type.str;
          fdp->stype.size = tdp_->size;

          mr_init_struct (tdp_);
          mr_ic_add (&mr_conf.type_by_name, tdp_);
          mr_add_type (tdp_);
        }
    }
  return (MR_SUCCESS);
}

/**
 * Gets enum value as integer
 * @param tdp type descriptor
 * @param data pointer on enum value
 * @return enum value
 */
mr_enum_value_t
mr_get_enum_value (mr_td_t * tdp, void * data)
{
  mr_enum_value_t enum_value = { 0 };
  /*
    Old versions of GCC (e.g. 4.x) caluculates sizeof for the type according alignment,
    but initialize only effective bytes i.e. for:

    typedef enum __attribute__ ((packed, aligned (sizeof (uint16_t)))) {} enum_t;

    sizeof (enum_t) == 2, but type has size only 1 byte
  */
  switch (tdp->param.enum_param.mr_type_effective)
    {
#define CASE_GET_ENUM_BY_TYPE(TYPE) case MR_TYPE_DETECT (TYPE): enum_value._unsigned = *(TYPE*)data; break;

      MR_FOREACH (CASE_GET_ENUM_BY_TYPE, uint8_t, int8_t, uint16_t, int16_t, uint32_t, int32_t, uint64_t, int64_t);
#ifdef HAVE_INT128
      MR_FOREACH (CASE_GET_ENUM_BY_TYPE, mr_uint128_t, mr_int128_t);
#endif /* HAVE_INT128 */

    default:
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
      memcpy (&enum_value, data, MR_MIN (tdp->param.enum_param.size_effective, sizeof (enum_value)));
#else /*  __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ */
#error Support for non little endian architectures to be implemented
#endif /* __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ */
      break;
    }
  return (enum_value);
}

/**
 * calculate a hash value for mr_fd_t
 * @param x pointer on mr_fd_t
 * @param context pointer on a context
 * @return hash value
 */
mr_hash_value_t
mr_enumfd_get_hash (mr_ptr_t x, const void * context)
{
  mr_ed_t * edp = x.ptr;
  return (mr_hash_block (&edp->value._unsigned, sizeof (edp->value._unsigned)));
}

/**
 * comparator for mr_fd_t sorting by enum value
 * @param x pointer on one mr_fd_t
 * @param y pointer on another mr_fd_t
 * @return comparation sign
 */
int
mr_ed_enum_value_cmp (mr_ptr_t x, mr_ptr_t y, const void * context)
{
  mr_ed_t * x_ = x.ptr;
  mr_ed_t * y_ = y.ptr;
  return ((x_->value._unsigned > y_->value._unsigned) -
          (x_->value._unsigned < y_->value._unsigned));
}

/**
 * Compares pointers on enum value descriptors for sorting by value.
 * @param x pointer on an enum value descriptor pointer
 * @param y pointer on another enum value descriptor pointer
 * @param context unused
 * @return comparation sign
 */
int
mr_ed_enum_value_cmp_sorting (mr_ptr_t x, mr_ptr_t y, const void * context)
{
  return (mr_ed_enum_value_cmp (*(void**)x.ptr, *(void**)y.ptr, context));
}

/**
 * New enum descriptor preprocessing. Enum literal values should be added to global lookup table and enum type descriptor should have a lookup by enum values.
 * @param tdp pointer on a new enum type descriptor
 */
void
mr_init_enum (mr_td_t * tdp)
{
  if (tdp->mr_type != MR_TYPE_ENUM)
    return;

  int i, count;
  for (count = 0; tdp->param.enum_param.enums[count] != NULL; ++count)
    tdp->param.enum_param.enums[count]->mr_type = tdp->param.enum_param.mr_type_effective;
  tdp->param.enum_param.enums_count = count;

  /*
    Old versions of GCC (e.g. 4.x) might have mismatched sizeof and effectivily used size for enums.
    Enums with __attribute__((packed, aligned (XXX))) have sizeof according to alignment, but compiler uses only bytes required for maximal enum value.
    E.g.
    typedef enum _enum_t __attribute__ ((packed, aligned (sizeof (short)))) {
    ZERO,
    MAX_VAL = 255,
    };
    Variable of this type will have sizeof == sizeof (short), but compiler will use only 1 byte, and second byte will be uninitialized.
    
    Here we determine effective type size.
  */
  switch (tdp->param.enum_param.mr_type_effective)
    {
#define CASE_SET_SIZE_BY_TYPE(TYPE) case MR_TYPE_DETECT (TYPE): tdp->param.enum_param.size_effective = sizeof (TYPE); break;

      MR_FOREACH (CASE_SET_SIZE_BY_TYPE, uint8_t, int8_t, uint16_t, int16_t, uint32_t, int32_t, uint64_t, int64_t, mr_uint128_t, mr_int128_t);

    default:
      tdp->param.enum_param.size_effective = tdp->size;

      switch (tdp->size)
        {
#define CASE_SET_TYPE_BY_SIZE(TYPE) case sizeof (TYPE): tdp->param.enum_param.mr_type_effective = MR_TYPE_DETECT (TYPE); break;

          MR_FOREACH (CASE_SET_TYPE_BY_SIZE, uint8_t, uint16_t, uint32_t, uint64_t, mr_uint128_t);
        default:
          tdp->param.enum_param.mr_type_effective = MR_TYPE_DETECT (int);
          tdp->param.enum_param.size_effective = sizeof (int);
          tdp->size = sizeof (int);
          break;
        }
      break;
    }

  mr_hsort (tdp->param.enum_param.enums, count, sizeof (tdp->param.enum_param.enums[0]), mr_ed_enum_value_cmp_sorting, NULL);

  int non_zero_cnt = 0;
  tdp->param.enum_param.is_bitmask = true;
  for (i = 0; i < count; ++i)
    {
      mr_enum_value_t value = tdp->param.enum_param.enums[i]->value;

      /*
        there is a corner case when enum has a single negative value which is a highest sign bit
        Compiler will extend sign bit to higher positoins and this value will not be classified
        as a power of two. That's why we need to truncate value to expected bit width before checking.
        Values of the full width of the value need no truncation, and a shift by the full width is undefined.
      */
      if (tdp->param.enum_param.size_effective < sizeof (value._unsigned))
        value._unsigned &= (UINT64_C (1) << (tdp->param.enum_param.size_effective * __CHAR_BIT__)) - 1;

      if (value._unsigned != 0)
        ++non_zero_cnt;
      
      if ((value._unsigned & (value._unsigned - 1)) != 0)
        tdp->param.enum_param.is_bitmask = false;
      
      /* the loaders copy names of enums to buffers on the stack of this length */
      size_t length = strlen (tdp->param.enum_param.enums[i]->name.str);
      if (mr_conf.enum_max_length < length)
        mr_conf.enum_max_length = length;

      /* adding to global lookup table by enum literal names */
      mr_ptr_t * result = mr_ic_add (&mr_conf.enum_by_name, tdp->param.enum_param.enums[i]);
      if (NULL == result)
        continue;

      mr_ed_t * edp = result->ptr;
      if ((edp != tdp->param.enum_param.enums[i]) &&
          (edp->value._unsigned != tdp->param.enum_param.enums[i]->value._unsigned))
        MR_MESSAGE (MR_LL_WARN, MR_MESSAGE_CONFLICTED_ENUMS, edp->name.str, tdp->type.str, value, edp->value._unsigned);
    }

  if (non_zero_cnt < 2)
    tdp->param.enum_param.is_bitmask = false;
}

/**
 * Counts the arguments of a function type. The list of arguments ends with NULL.
 * @param tdp type descriptor, other types are ignored
 */
void
mr_init_func (mr_td_t * tdp)
{
  if (tdp->mr_type != MR_TYPE_FUNC_TYPE)
    return;
  if (tdp->param.func_param.args == NULL)
    return;

  int i;
  for (i = 0; tdp->param.func_param.args[i] != NULL; ++i);
  tdp->param.func_param.args_count = i;
}

/**
 * Get enum by value.
 *
 * @param tdp pointer on a type descriptor
 * @param value enums value
 * @return pointer on enum value descriptor (mr_fd_t*) or NULL is value was not found
 */
mr_ed_t *
mr_get_enum_by_value (mr_td_t * tdp, mr_enum_value_t value)
{
  unsigned idx;
  uintptr_t key = (uintptr_t)&value - offsetof (mr_ed_t, value);
  mr_ic_rarray_t ic_rarray = {
    .ra = (mr_ptr_t*)tdp->param.enum_param.enums,
    .size = tdp->param.enum_param.enums_count * sizeof (tdp->param.enum_param.enums[0]),
  };
  int diff = mr_ic_sorted_array_find_idx (key, &ic_rarray, mr_ed_enum_value_cmp, NULL, &idx);
  return (diff ? NULL : tdp->param.enum_param.enums[idx]);
}

/**
 * Enum literal name lookup function.
 * @param value address for enum value to store
 * @param name literal name of enum to lookup
 * @return status
 */
mr_ed_t *
mr_get_enum_by_name (char * name)
{
  mr_hashed_string_t hashed_name = { .str = name, .hash_value = mr_hash_str (name), }; 
  uintptr_t key = (uintptr_t)&hashed_name - offsetof (mr_ed_t, name);
  mr_ptr_t * result = mr_ic_find (&mr_conf.enum_by_name, key);
  return (result ? result->ptr : NULL);
}

/**
 * Bitfield initialization. We need to calculate offset and shift. Width was initialized by macro.
 * @param fdp pointer on a field descriptor
 * @return status
 */
static void
mr_fd_init_bitfield_params (mr_fd_t * fdp)
{
  if (fdp->stype.mr_type != MR_TYPE_BITFIELD)
    return;

  int i, j;
  if (fdp->bitfield_param.initialized)
    return;
  
  fdp->bitfield_param.initialized = true;

  if (NULL == fdp->bitfield_param.bitfield)
    return;
  
  for (i = 0; i < fdp->bitfield_param.size; ++i)
    if (fdp->bitfield_param.bitfield[i])
      break;
  /* if bitmask is clear then there is no need to initialize anything */
  if (i >= fdp->bitfield_param.size)
    return;

  fdp->offset = i;
  for (i = 0; i < __CHAR_BIT__; ++i)
    if (fdp->bitfield_param.bitfield[fdp->offset] & (1 << i))
      break;
  fdp->bitfield_param.shift = i;
  fdp->bitfield_param.width = 0;
  for (j = fdp->offset; j < fdp->bitfield_param.size; ++j)
    {
      for ( ; i < __CHAR_BIT__; ++i)
        if (fdp->bitfield_param.bitfield[j] & (1 << i))
          ++fdp->bitfield_param.width;
        else
          break;
      if (i < __CHAR_BIT__)
        break;
      i = 0;
    }
}

/**
 * Returns the size of a basic type.
 * @param mr_type Metaresc type
 * @return size in bytes or 0 for types without a fixed size
 */
mr_size_t
mr_type_size (mr_type_t mr_type)
{
#define MR_TYPE_SIZE(TYPE) [MR_TYPE_DETECT (TYPE)] = sizeof (TYPE),
  static mr_size_t types_sizes[MR_TYPE_LAST] =
    {
      [MR_TYPE_VOID] = sizeof (void*),
      [MR_TYPE_POINTER] = sizeof (void*),
      [MR_TYPE_FUNC] = sizeof (void*),
      [MR_TYPE_FUNC_TYPE] = sizeof (void*),
      MR_FOREACH (MR_TYPE_SIZE,
                  string_t, mr_static_string_t, char, bool,
                  int8_t, uint8_t, int16_t, uint16_t, int32_t, uint32_t, int64_t, uint64_t, mr_int128_t, mr_uint128_t,
                  float, complex_float_t, double, complex_double_t, long_double_t, complex_long_double_t)
    };

  if ((mr_type >= 0) && (mr_type < MR_TYPE_LAST))
    return (types_sizes[mr_type]);
  return (0);
}

/**
 * Accounts the name of a field that is looked up by name in a structure or
 * a union, so a loader can read a name to a buffer on the stack.
 * @param struct_param parameters of the structure or the union
 * @param fdp field descriptor
 */
static void
mr_update_field_name_max_length (mr_struct_param_t * struct_param, mr_fd_t * fdp)
{
  size_t length = strlen (fdp->name.str);
  if (struct_param->field_name_max_length < length)
    struct_param->field_name_max_length = length;
}

/**
 * Add type to union mr_ptr_t.
 * @param tdp a pointer on statically initialized type descriptor
 * @return status
 */
static mr_status_t
mr_register_type_pointer (mr_td_t * tdp)
{
  static mr_td_t * union_tdp = NULL;
  /* check that mr_ptr_t is already registered */
  if (NULL == union_tdp)
    {
      union_tdp = mr_get_td_by_name_internal ("mr_ptr_t");
      if (NULL == union_tdp)
        return (MR_SUCCESS);
    }
  /* check that requested type is already registered */
  if (NULL != mr_get_fd_by_name (union_tdp, tdp->type.str))
    return (MR_SUCCESS);

  mr_fd_t * fdp = &tdp->mr_ptr_fd;
  *fdp = *union_tdp->param.struct_param.fields[0];
  fdp->stype.type = tdp->type.str;
  fdp->name = tdp->type;
  fdp->stype.mr_type = MR_TYPE_POINTER;
  fdp->stype.mr_type_aux = tdp->mr_type;
  fdp->stype.tdp = tdp;
  fdp->mr_type_base = tdp->mr_type;

  mr_ic_add (&mr_conf.field_by_name, fdp);
  mr_ic_add (&mr_conf.field_by_name_and_type, fdp);
  mr_update_field_name_max_length (&union_tdp->param.struct_param, fdp);

  return ((NULL == mr_ic_add (&union_tdp->param.struct_param.field_by_name, fdp)) ? MR_FAILURE : MR_SUCCESS);
}

/**
 * Checks whether a type name ends with '*' and cuts the '*' with the
 * whitespaces before it.
 * @param type type name, modified in place
 * @return true if the type is a pointer
 */
static bool
mr_type_is_a_pointer (char * type)
{
  if ((NULL == type) || (0 == type[0]))
    return (false);
  /* auto detect pointers */
  char * end = &type[strlen (type) - 1];
  if ('*' == *end)
    {
      /* remove whitespaces before * */
      while (isspace (end[-1]))
        --end;
      *end = 0; /* trancate type name */
      return (true);
    }
  return (false);
}

/**
 * Parses the dimensions of an array from a type name and cuts them. Extra
 * dimensions are folded into the last one. A one dimensional char array
 * stays a char array.
 * @param stype type of a field that receives the dimensions
 * @param type type name, modified in place
 * @return true if the type is an array
 */
static bool
mr_type_is_an_array (mr_stype_t * stype, char * type)
{
  if ((NULL == type) || (0 == type[0]))
    return (false);

  mr_array_dimensions_t dim = {};
  char * open_bracket;
  for (open_bracket = strchr (type, '['); open_bracket != NULL; open_bracket = strchr (open_bracket + 1, '['))
    {
      *open_bracket = 0;

      int count = atoi (open_bracket + 1);
      if (dim.dim_count < sizeof (dim.dim) / sizeof (dim.dim[0]))
        dim.dim[dim.dim_count++] = count;
      else
        dim.dim[dim.dim_count - 1] *= count;
    }

  if ((dim.dim_count > 0) &&
      !((stype->mr_type == MR_TYPE_CHAR_ARRAY) && (dim.dim_count == 1)))
    {
      stype->dim = dim;
      stype->is_array = true;
    }

  return (stype->is_array);
}

/**
 * Type name clean up. We need to drop all key words.
 * @param fdp pointer on a field descriptor
 * @return status
 */
static void
mr_normalize_type (char * type)
{
  static char * keywords[] =
    {
      MR_STRUCT_KEYWORD,
      MR_UNION_KEYWORD,
      MR_ENUM_KEYWORD,
      MR_ATOMIC_KEYWORD,
      "const",
      "__const",
      "__const__",
      "volatile",
      "__volatile",
      "__volatile__",
      "restrict",
      "__restrict",
      "__restrict__",
    };
  static bool isdelimiter [1 << (__CHAR_BIT__ * sizeof (uint8_t))] =
    {
      [0] = true,
      [(uint8_t)' '] = true,
      [(uint8_t)'\t'] = true,
      [(uint8_t)'('] = true,
      [(uint8_t)')'] = true,
      [(uint8_t)'*'] = true,
    };
  int i;

  for (i = 0; i < sizeof (keywords) / sizeof (keywords[0]); ++i)
    {
      int length = strlen (keywords[i]);
      char * ptr = type;
      for (;;)
        {
          char * found = strstr (ptr, keywords[i]);
          if (NULL == found)
            break;
          if (isdelimiter[(uint8_t)found[length]] && ((found == type) || isdelimiter[(uint8_t)found[-1]]))
            memset (found, ' ', length); /* replaced all keywords on spaces */
          ptr = &found[length]; /* keyword might be a part of type name and we need to start search of keyword from next symbol */
        }
    }

  /* remove parentheses '()' from the type. It may come from _Atomic() modifier detected by __builtin_dump_struct */
  char * parentheses;
  for (parentheses = "()"; *parentheses; ++parentheses)
    for (;;)
      {
        char * found = strchr (type, *parentheses);
        if (NULL == found)
          break;
        *found = ' ';
      }

  /* we need to squeeze all space characters including trailing spaces */
  bool prev_is_space = false;
  char * ptr = type;
  for (i = 0; isspace (type[i]); ++i);
  for (; type[i]; ++i)
    if (isspace (type[i]))
      prev_is_space = true;
    else
      {
        if (prev_is_space)
          *ptr++ = ' ';
        *ptr++ = type[i];
        prev_is_space = false;
      }
  *ptr = 0;
}

/**
 * Resolves the type of a field or argument from its type name: enums, arrays,
 * pointers and registered types. Sets mr_type, mr_type_aux and tdp.
 * @param stype type to resolve
 */
static void
mr_detect_structured_type (mr_stype_t * stype)
{
#define MR_TYPES_SKIP_RESOLUTION (0 MR_FOREACH (MR_ONE_SHIFT, MR_TYPE_VOID, MR_TYPE_FUNC))
  if (((MR_TYPES_SKIP_RESOLUTION >> stype->mr_type) & 1) || (NULL == stype->type))
    return;

  int type_name_length = strlen (stype->type);
  char type[type_name_length + 1];

  strcpy (type, stype->type);
  mr_type_is_an_array (stype, type);
  mr_normalize_type (type);

  mr_td_t * tdp = mr_get_td_by_name_internal (type);
  if (tdp)
    {
      if (MR_TYPE_BITFIELD == stype->mr_type)
        stype->mr_type_aux = tdp->mr_type; /* enums case */
      else if (((0 MR_FOREACH (MR_ONE_SHIFT, MR_TYPE_NONE, MR_TYPE_INT8, MR_TYPE_UINT8, MR_TYPE_INT16, MR_TYPE_UINT16, MR_TYPE_INT32, MR_TYPE_UINT32, MR_TYPE_INT64, MR_TYPE_UINT64, MR_TYPE_INT128, MR_TYPE_UINT128)) >> stype->mr_type) & 1)
        stype->mr_type = tdp->mr_type; /* enums case */
    }
  else if ((((0 MR_FOREACH (MR_ONE_SHIFT, MR_TYPE_NONE, MR_TYPE_POINTER)) >> stype->mr_type) & 1)
           && mr_type_is_a_pointer (type))
    {
      stype->mr_type = MR_TYPE_POINTER;
      tdp = mr_get_td_by_name_internal (type);
      if (tdp)
        stype->mr_type_aux = tdp->mr_type;
      else if ((((0 MR_FOREACH (MR_ONE_SHIFT, MR_TYPE_NONE, MR_TYPE_POINTER)) >> stype->mr_type_aux) & 1)
               && mr_type_is_a_pointer (type))
        {
          stype->mr_type_aux = MR_TYPE_POINTER;
          tdp = mr_get_td_by_name_internal (type);
        }
    }

  /* pointers on a basic types were detected by MR_TYPE_DETECT_PTR into mr_type_aux */
  if ((MR_TYPE_NONE == stype->mr_type) && (stype->mr_type_aux != MR_TYPE_NONE))
    stype->mr_type = MR_TYPE_POINTER;

  /* if field type was not detected, but it's mr_type_class is a MR_POINTER_TYPE_CLASS, then we will treat it as void pointer */
  if ((MR_TYPE_NONE == stype->mr_type) && (MR_POINTER_TYPE_CLASS == stype->mr_type_class) && !stype->is_array)
    stype->mr_type = MR_TYPE_POINTER;

  if (MR_TYPE_POINTER == stype->mr_type)
    {
      if (MR_TYPE_NONE == stype->mr_type_aux)
        stype->mr_type_aux = MR_TYPE_VOID;
    }
  else if (MR_TYPE_NONE == stype->mr_type)
    stype->mr_type = MR_TYPE_VOID;

#define MR_TYPE_NAME(TYPE) [MR_TYPE_DETECT (TYPE)] = #TYPE,
  static char * type_name[] = {
    MR_FOREACH (MR_TYPE_NAME,
                void, string_t, char, bool,
                int8_t, uint8_t, int16_t, uint16_t, int32_t, uint32_t, int64_t, uint64_t, mr_int128_t, mr_uint128_t,
                float, complex_float_t, double, complex_double_t, long_double_t, complex_long_double_t)
  };
  static mr_td_t * type_tdp[sizeof (type_name) / sizeof (type_name[0])] = {0};

  mr_type_t mr_type = (((0 MR_FOREACH (MR_ONE_SHIFT, MR_TYPE_BITFIELD, MR_TYPE_POINTER)) >> stype->mr_type) & 1)
    ? stype->mr_type_aux : stype->mr_type;
  if ((mr_type > 0) && (mr_type < sizeof (type_name) / sizeof (type_name[0])))
    if (type_name[mr_type])
      {
        if (NULL == type_tdp[mr_type])
          type_tdp[mr_type] = mr_get_td_by_name_internal (type_name[mr_type]);
        tdp = type_tdp[mr_type];
      }

  stype->tdp = tdp;

  if (stype->is_array)
    {
      stype->mr_type_aux = stype->mr_type;
      stype->mr_type = MR_TYPE_ARRAY;
    }
  if (stype->is_bitfield)
    {
      stype->mr_type_aux = stype->mr_type;
      stype->mr_type = MR_TYPE_BITFIELD;
    }

  if (stype->size != 0)
    return;

  stype->size = mr_type_size (stype->mr_type);
  if (stype->size != 0)
    return;

  if (stype->tdp)
    stype->size = stype->tdp->size;

  if (MR_TYPE_ARRAY == stype->mr_type)
    {
      int i;
      if (MR_TYPE_POINTER == stype->mr_type_aux)
        stype->size = sizeof (void*);
      for (i = stype->dim.dim_count - 1; i >= 0; --i)
        stype->size *= stype->dim.dim[i];
    }
}

/**
 * Resolves the type of a field and sets its base type.
 * @param fdp field descriptor, may be NULL
 */
static void
mr_fd_detect_field_type (mr_fd_t * fdp)
{
  if (NULL == fdp)
    return;

  mr_detect_structured_type (&fdp->stype);

  fdp->mr_type_base = fdp->stype.tdp ? fdp->stype.tdp->mr_type : MR_TYPE_VOID;
}

/**
 * Initialize fields that are pointers on functions. Detects types of arguments.
 * @param fdp pointer on a field descriptor
 * @return status
 */
static void
mr_func_field_detect (mr_fd_t * fdp)
{
  if (fdp->stype.mr_type != MR_TYPE_FUNC)
    return;

  static mr_td_t * mr_func_tdp = NULL;
  if (mr_func_tdp == NULL)
    mr_func_tdp = mr_get_td_by_name_internal ("mr_func_t");
  fdp->stype.tdp = mr_func_tdp;

  int i;
  for (i = 0; fdp->func_param.args[i] != NULL; ++i)
    mr_detect_structured_type (fdp->func_param.args[i]);
  fdp->func_param.args_count = i;
}

/**
 * Sets the size of the resource of a field from the size of its resource
 * type, if the size is not set.
 * @param fdp field descriptor
 * @return MR_SUCCESS
 */
static mr_status_t
mr_fd_detect_res_size (mr_fd_t * fdp)
{
  if ((0 == fdp->MR_SIZE) && (fdp->res_type != NULL) && (fdp->res.ptr != NULL))
    {
      mr_td_t * res_tdp = mr_get_td_by_name_internal (fdp->res_type);
      if (res_tdp != NULL)
        fdp->MR_SIZE = res_tdp->size;
    }
  return (MR_SUCCESS);
}

/**
 * Hash function for a lookup of union discriminator overrides by value.
 * @param x union discriminator override
 * @param context unused
 * @return hash value of the override value
 */
mr_hash_value_t
mr_ud_override_hash (mr_ptr_t x, const void * context)
{
  mr_ud_override_t * udo = x.ptr;
  return (mr_hash_block (&udo->value, sizeof (udo->value)));
}

/**
 * Compares union discriminator overrides by value.
 * @param x union discriminator override
 * @param y another union discriminator override
 * @param context unused
 * @return comparation sign
 */
int
mr_ud_override_cmp (mr_ptr_t x, mr_ptr_t y, const void * context)
{
  mr_ud_override_t * _x = x.ptr;
  mr_ud_override_t * _y = y.ptr;
  return ((_x->value > _y->value) - (_x->value < _y->value));
}

/**
 * Builds the lookup table of union discriminator overrides of a union field.
 * The overrides come from the resource of the field of type mr_ud_override_t.
 * Overrides with unknown branch names are skipped with a warning.
 * @param fdp field descriptor
 * @return status
 */
static mr_status_t
mr_fd_init_ud_overrides (mr_fd_t * fdp)
{
  if (!((MR_UNION_TYPES >> fdp->mr_type_base) & 1))
    return (MR_SUCCESS);

  if ((NULL == fdp->res.ptr) || (NULL == fdp->res_type) || (0 == fdp->MR_SIZE))
    return (MR_SUCCESS);

  if (strcmp (fdp->res_type, "mr_ud_override_t") != 0)
    return (MR_SUCCESS);

  mr_ic_new (&fdp->union_param, mr_ud_override_hash, mr_ud_override_cmp, "mr_ud_override_t", MR_IC_HASH, NULL);

  mr_status_t status = MR_SUCCESS;
  int i, count = fdp->MR_SIZE / sizeof (mr_ud_override_t);
  mr_ud_override_t * ud_overrides = fdp->res.ptr;
  for (i = 0; i < count; ++i)
    {
      if (ud_overrides[i].type != NULL)
        ud_overrides[i].typed_value.ptr = &ud_overrides[i].value;
      ud_overrides[i].fdp = mr_get_fd_by_name (fdp->stype.tdp, ud_overrides[i].discriminator);
      if (NULL == ud_overrides[i].fdp)
        {
          MR_MESSAGE (MR_LL_WARN, MR_MESSAGE_INVALID_OVERRIDE, ud_overrides[i].value, ud_overrides[i].discriminator);
          continue;
        }
      
      mr_ptr_t * add = mr_ic_add (&fdp->union_param, &ud_overrides[i]);
      if (NULL == add)
        {
          status = MR_FAILURE;
          break;
        }
      
      mr_ud_override_t * udo = add->ptr;
      if (strcmp (udo->discriminator, ud_overrides[i].discriminator) != 0)
        MR_MESSAGE (MR_LL_WARN, MR_MESSAGE_CONFLICTED_OVERRIDES, udo->value, udo->discriminator, ud_overrides[i].discriminator);
    }

  return (status);
}

/**
 * Nornalize field name
 * @param tdp pointer on a type descriptor
 */
static void
mr_normalize_field_name (mr_fd_t * fdp)
{
  /*
    Check names of the fields.
    MR_VOID definitions may contain brackets (for arrays) or braces (for function pointers) or collon (for bitfields).
  */
  char * name = fdp->name.str;
  if (name && name[0] && (MR_TYPE_VOID == fdp->stype.mr_type))
    {
      for (; !(isalnum (*name) || (*name == '_')); ++name); /* skip invalid characters */
      fdp->name.str = name;
      for (; isalnum (*name) || (*name == '_'); ++name); /* skip valid characters */
      if (*name) /* strings with field names might be in read-only memory. For VOID names are saved in writable memory. */
        *name = 0; /* truncate on first invalid charecter */
    }
}

/**
 * Initialize fields descriptors. Everytnig that was not properly initialized in macro.
 * @param tdp pointer on a type descriptor
 * @param args auxiliary arguments
 * @return status
 */
static void
mr_init_struct (mr_td_t * tdp)
{
  if (!((MR_STRUCT_TYPES >> tdp->mr_type) & 1))
    return;

  int count;
  for (count = 0; tdp->param.struct_param.fields[count] != NULL; ++count)
    mr_normalize_field_name (tdp->param.struct_param.fields[count]);
  tdp->param.struct_param.fields_count = count;

  mr_anon_unions_extract (tdp); /* important to extract unions before building index over fields */

  mr_ic_new (&tdp->param.struct_param.field_by_name, mr_fd_name_get_hash, mr_fd_name_cmp, "mr_fd_t", MR_IC_STATIC_ARRAY, NULL);
  mr_ic_index (&tdp->param.struct_param.field_by_name, (mr_ptr_t*)tdp->param.struct_param.fields,
               tdp->param.struct_param.fields_count * sizeof (tdp->param.struct_param.fields[0]));

  tdp->param.struct_param.field_name_max_length = 0;
  int i;
  for (i = 0; i < tdp->param.struct_param.fields_count; ++i)
    mr_update_field_name_max_length (&tdp->param.struct_param, tdp->param.struct_param.fields[i]);
}

/**
 * Resolves the types of the arguments of a function type.
 * @param tdp type descriptor, other types are ignored
 */
static void
mr_detect_func_args_types (mr_td_t * tdp)
{
  if (tdp->mr_type != MR_TYPE_FUNC_TYPE)
    return;

  int i;
  for (i = 0; i < tdp->param.func_param.args_count; ++i)
    mr_detect_structured_type (tdp->param.func_param.args[i]);
}

/**
 * Resolves the types of the fields of a structure or union, initializes their
 * resources, bit-fields and union overrides, and registers the fields in the
 * global lookup tables. Sets the size of anonymous unions.
 * @param tdp type descriptor, other types are ignored
 */
static void
mr_detect_struct_fields (mr_td_t * tdp)
{
  if (!((MR_STRUCT_TYPES >> tdp->mr_type) & 1))
    return;

  int i;
  for (i = 0; i < tdp->param.struct_param.fields_count; ++i)
    {
      mr_fd_t * fdp = tdp->param.struct_param.fields[i];
      mr_fd_detect_field_type (fdp);
      mr_fd_detect_res_size (fdp);
      mr_fd_init_ud_overrides (fdp);
      mr_func_field_detect (fdp);
      mr_fd_init_bitfield_params (fdp);
#define MR_ANON_UNION_TYPES (0 MR_FOREACH (MR_ONE_SHIFT, MR_TYPE_ANON_UNION, MR_TYPE_NAMED_ANON_UNION))
      if ((MR_ANON_UNION_TYPES >> tdp->mr_type) & 1)
        {
          fdp->offset = 0;
          if (tdp->size < fdp->stype.size)
            tdp->size = fdp->stype.size; /* find union max size member */
        }

      if (fdp->name.str)
        {
          mr_ic_add (&mr_conf.field_by_name, fdp);
          if (fdp->stype.tdp)
            mr_ic_add (&mr_conf.field_by_name_and_type, fdp);
        }
    }

  /*
    fields descriptors might be generated in an arbitrary order
    if user used macro language only for meta data generation and
    types were defined with a standard typedefs.
    Here we sort structures fields by offset, and field size as second dimension.
    Zero size fields will have the same offsets with the field declared afterwards.
  */
  if (tdp->mr_type == MR_TYPE_STRUCT)
    mr_hsort (tdp->param.struct_param.fields,
              tdp->param.struct_param.fields_count,
              sizeof (tdp->param.struct_param.fields[0]),
              mr_fd_offset_cmp_sorting, NULL);
}

/**
 * Lookup field descriptor by field name
 * @param tdp a pointer on a type descriptor
 * @param name name of the field
 * @return pointer on field descriptor or NULL
 */
mr_fd_t *
mr_get_fd_by_name (mr_td_t * tdp, char * name)
{
  if (NULL == tdp)
    return (NULL);
  if (!((MR_STRUCT_TYPES >> tdp->mr_type) & 1))
    return (NULL);
  mr_hashed_string_t hashed_name = { .str = name, .hash_value = mr_hash_str (name), };
  uintptr_t key = (uintptr_t)&hashed_name - offsetof (mr_fd_t, name);
  mr_ptr_t * result = mr_ic_find (&tdp->param.struct_param.field_by_name, key);
  return (result ? result->ptr : NULL);
}

/**
 * Marks fields of a type as void, so they are skipped on save and load.
 * Unknown types and fields are reported as warnings.
 * @param type type name
 * @param name names of the fields, the list ends with NULL
 */
void __attribute__ ((sentinel(0)))
mr_type_void_fields_impl (char * type, char * name, ...)
{
  va_list args;
  va_start (args, name);

  mr_conf_init ();

  if (type == NULL)
    {
      MR_MESSAGE (MR_LL_WARN, MR_MESSAGE_UNEXPECTED_NULL_POINTER);
      return;
    }
  
  mr_td_t * tdp = mr_get_td_by_name_internal (type);
  if (tdp == NULL)
    {
      MR_MESSAGE (MR_LL_WARN, MR_MESSAGE_NO_TYPE_DESCRIPTOR, type);
      return;
    }

  for ( ; name; name = va_arg (args, char *))
    {
      mr_fd_t * fdp = mr_get_fd_by_name (tdp, name);
      if (NULL == fdp)
        MR_MESSAGE (MR_LL_WARN, MR_MESSAGE_FIELD_NOT_FOUND, name, type);
      else if (fdp->stype.mr_type != MR_TYPE_VOID)
        {
          if ((fdp->stype.mr_type != MR_TYPE_BITFIELD) &&
              (fdp->stype.mr_type != MR_TYPE_ARRAY) &&
              (fdp->stype.mr_type != MR_TYPE_POINTER))
            fdp->stype.mr_type_aux = fdp->stype.mr_type;
          fdp->stype.mr_type = MR_TYPE_VOID;
        }
    }

  va_end (args);
}

/**
 * Finds a field by name among the fields of all registered types.
 * @param name field name
 * @param type type name of the field or NULL for a lookup by name only
 * @return field descriptor or NULL if not found
 */
mr_fd_t *
mr_get_any_fd_by_name (const char * name, const char * type)
{
  mr_td_t * tdp = mr_get_td_by_name_internal (type);
  mr_fd_t fd_ = { .name.str = (char*)name, .name.hash_value = 0, .stype.tdp = tdp, };
  mr_ic_t * ic = tdp ? &mr_conf.field_by_name_and_type : &mr_conf.field_by_name;
  mr_ptr_t * find = mr_ic_find (ic, &fd_);
  return (find ? find->ptr : NULL);
}

/**
 * Add type description into repository
 * @param tdp a pointer on statically initialized type descriptor
 */
void
mr_add_type (mr_td_t * tdp)
{
  if (NULL == tdp)
    return;
  if ((MR_TYPE_NONE == tdp->mr_type) || tdp->next)
    return; /* skip types that were not properly detected */

  tdp->next = mr_conf.td_list;
  mr_conf.td_list = tdp;
}

/**
 * Adds type descriptors extracted from DWARF to the list processed by
 * mr_conf_init.
 * @param mr_dwarf descriptors of types and variables
 */
void
mr_add_dwarf (mr_dwarf_t * mr_dwarf)
{
  mr_dwarf->next = mr_conf.dwarf_list;
  mr_conf.dwarf_list = mr_dwarf;
}

/**
 * Sets the size of the resource of a type from the size of its resource
 * type, if the size is not set.
 * @param tdp type descriptor
 */
static void
mr_td_detect_res_size (mr_td_t * tdp)
{
  if ((0 == tdp->MR_SIZE) && (tdp->res_type != NULL) && (tdp->res.ptr != NULL))
    {
      mr_td_t * res_tdp = mr_get_td_by_name_internal (tdp->res_type);
      if (res_tdp != NULL)
        tdp->MR_SIZE = res_tdp->size;
    }
}

/**
 * Checks the type of a field and replaces invalid types with void. Types that
 * are not supported by the field declaration are reported.
 * @param stype type of a field
 * @return status
 */
static mr_status_t
mr_validate_stype (mr_stype_t * stype)
{
  mr_status_t status = MR_SUCCESS;

  switch (stype->mr_type)
    {
    case MR_TYPE_VOID:
    case MR_TYPE_FUNC:
      break;

    case MR_TYPE_NONE:
    case MR_TYPE_END_ANON_UNION:
    case MR_TYPE_LAST:
      stype->mr_type = MR_TYPE_VOID;
      break;
      
    case MR_TYPE_CHAR_ARRAY:
      if (stype->tdp)
        if (stype->tdp->mr_type == MR_TYPE_CHAR)
          break;
      __attribute__ ((fallthrough));
      
    case MR_TYPE_STRING:
    case MR_TYPE_CHAR:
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
      if (stype->tdp)
        if (stype->mr_type != stype->tdp->mr_type)
          status = MR_FAILURE;
      break;
      
    case MR_TYPE_BITFIELD:
      if (!((MR_INT_TYPES >> stype->mr_type_aux) & 1))
        status = MR_FAILURE;
      if (((MR_TYPED_TYPES >> stype->mr_type_aux) & 1) && (stype->tdp == NULL))
        status = MR_FAILURE;
      if (((MR_TYPED_TYPES >> stype->mr_type_aux) & 1) && stype->tdp)
        if (stype->mr_type_aux != stype->tdp->mr_type)
          status = MR_FAILURE;
      break;
      
#define VALID_POINTER_AUX_TYPES (0 MR_FOREACH (MR_ONE_SHIFT, MR_TYPE_STRING, MR_TYPE_CHAR_ARRAY, MR_TYPE_CHAR, MR_TYPE_VOID, MR_TYPE_BOOL, MR_TYPE_INT8, MR_TYPE_UINT8, MR_TYPE_INT16, MR_TYPE_UINT16, MR_TYPE_INT32, MR_TYPE_UINT32, MR_TYPE_INT64, MR_TYPE_UINT64, MR_TYPE_INT128, MR_TYPE_UINT128, MR_TYPE_FLOAT, MR_TYPE_COMPLEX_FLOAT, MR_TYPE_DOUBLE, MR_TYPE_COMPLEX_DOUBLE, MR_TYPE_LONG_DOUBLE, MR_TYPE_COMPLEX_LONG_DOUBLE, MR_TYPE_STRUCT, MR_TYPE_ENUM, MR_TYPE_FUNC_TYPE, MR_TYPE_POINTER, MR_TYPE_UNION))

    case MR_TYPE_ARRAY:
      if (MR_TYPE_VOID == stype->mr_type_aux)
        status = MR_FAILURE;
      __attribute__ ((fallthrough));

    case MR_TYPE_POINTER:
      if (MR_TYPE_POINTER == stype->mr_type_aux)
        {
          if (stype->tdp == NULL)
            status = MR_FAILURE;
          break;
        }
      if (!((VALID_POINTER_AUX_TYPES >> stype->mr_type_aux) & 1))
        status = MR_FAILURE;
      if (stype->tdp)
        if (stype->mr_type_aux != stype->tdp->mr_type)
          status = MR_FAILURE;
      if (((MR_TYPED_TYPES >> stype->mr_type_aux) & 1) && (stype->tdp == NULL))
	status = MR_FAILURE;
      break;
      
    case MR_TYPE_STRUCT:
    case MR_TYPE_ENUM:
    case MR_TYPE_UNION:
    case MR_TYPE_ANON_UNION:
    case MR_TYPE_NAMED_ANON_UNION:
      if (stype->tdp == NULL)
        status = MR_FAILURE;
      else if (stype->mr_type != stype->tdp->mr_type)
        status = MR_FAILURE;
      break;
    }

  if (status != MR_SUCCESS)
    {
      if (stype->mr_type != MR_TYPE_POINTER)
        stype->mr_type = MR_TYPE_VOID;
      stype->mr_type_aux = MR_TYPE_VOID;
    }
  return (status);
}

/**
 * Validates the types of all fields of a structure or union.
 * @param tdp type descriptor, other types are ignored
 */
static void
mr_validate_td (mr_td_t * tdp)
{
  if (!((MR_STRUCT_TYPES >> tdp->mr_type) & 1))
    return;

  int i;
  for (i = 0; i < tdp->param.struct_param.fields_count; ++i)
    mr_validate_stype (&tdp->param.struct_param.fields[i]->stype);
}

/**
 * Detects whether a type may be a union discriminator: an integer, a string, a
 * char array, or a structure whose first field may be one. The flag is set on
 * all structures along the chain of first fields.
 * @param tdp type descriptor
 */
static void
mr_type_is_union_discriminator (mr_td_t * tdp)
{
  mr_td_t * resolve_to;
  for (resolve_to = tdp; resolve_to && !resolve_to->is_union_discriminator_set; resolve_to = resolve_to->param.struct_param.fields[0]->stype.tdp)
    {
      resolve_to->is_union_discriminator_set = true;
      if (((MR_STRUCT_TYPES >> resolve_to->mr_type) & 1) &&
          (resolve_to->param.struct_param.fields_count >= 1))
        continue;
#define MR_UNION_RESOLVABLE_TYPES (MR_INT_TYPES MR_FOREACH (MR_ONE_SHIFT, MR_TYPE_STRING, MR_TYPE_CHAR_ARRAY))
      resolve_to->is_union_discriminator = (MR_UNION_RESOLVABLE_TYPES >> resolve_to->mr_type) & 1;
      break;
    }
  if (resolve_to && resolve_to->is_union_discriminator)
    for (resolve_to = tdp; resolve_to && !resolve_to->is_union_discriminator; resolve_to = resolve_to->param.struct_param.fields[0]->stype.tdp)
      resolve_to->is_union_discriminator = true;
}

/**
 * Sets default resources of fields from naming conventions: a pointer or
 * array 'x' gets the size field 'x_count' or 'x_size', a union 'x' gets the
 * discriminator 'x_discriminator'.
 * @param tdp type descriptor, other types are ignored
 */
void mr_augment_fields (mr_td_t * tdp)
{
  if (!((MR_STRUCT_TYPES >> tdp->mr_type) & 1))
    return;

  int i;
  for (i = 0; i < tdp->param.struct_param.fields_count; ++i)
    {
      mr_fd_t * fdp = tdp->param.struct_param.fields[i];
      if ((fdp == NULL) || (fdp->name.str == NULL))
        continue;

      int name_length = strlen (fdp->name.str);
      if (((fdp->stype.mr_type == MR_TYPE_POINTER) || (fdp->stype.mr_type == MR_TYPE_ARRAY)) &&
          (fdp->res_type == NULL) && (fdp->res.ptr == NULL))
        {
          char count_field[name_length + sizeof (MR_POINTER_COUNT_SUFFIX_STR)];
          strcpy (count_field, fdp->name.str);
          strcat (count_field, MR_POINTER_COUNT_SUFFIX_STR);
          mr_fd_t * count_field_fdp = mr_get_any_fd_by_name (count_field, NULL);

          if (count_field_fdp != NULL)
            {
              fdp->res_type = "count_field_name";
              fdp->res.string = count_field_fdp->name.str;
            }
          else
            {
              char size_field[name_length + sizeof (MR_POINTER_SIZE_SUFFIX_STR)];
              strcpy (size_field, fdp->name.str);
              strcat (size_field, MR_POINTER_SIZE_SUFFIX_STR);
              mr_fd_t * size_field_fdp = mr_get_any_fd_by_name (size_field, NULL);

              if (size_field_fdp != NULL)
                {
                  fdp->res_type = "size_field_name";
                  fdp->res.string = size_field_fdp->name.str;
                }
            }
        }

      if (((fdp->stype.mr_type == MR_TYPE_UNION) || (fdp->stype.mr_type == MR_TYPE_ANON_UNION) ||
           (fdp->stype.mr_type_aux == MR_TYPE_UNION) || (fdp->stype.mr_type_aux == MR_TYPE_ANON_UNION)) &&
          ((fdp->meta == NULL) || (0 == fdp->meta[0])))
        {
          char ud_field[name_length + sizeof (MR_UNION_DISCRIMINATOR_SUFFIX_STR)];
          strcpy (ud_field, fdp->name.str);
          strcat (ud_field, MR_UNION_DISCRIMINATOR_SUFFIX_STR);
          mr_fd_t * ud_field_fdp = mr_get_any_fd_by_name (ud_field, NULL);
          fdp->meta = (ud_field_fdp != NULL) ? ud_field_fdp->name.str : "";
        }
    }
}

/**
 * Sorts the list of types by the producer of their descriptors, so
 * descriptors of preferred producers are registered first. The order within
 * one producer is kept.
 * @param tdp list of type descriptors
 * @return sorted list
 */
static mr_td_t *
mr_sort_td (mr_td_t * tdp)
{
  mr_td_t * by_producer[MR_TDP_LAST];

  memset (by_producer, 0, sizeof (by_producer));
  while (tdp)
    {
      mr_td_t * next = tdp->next;
      if (tdp->td_producer < MR_TDP_LAST)
        {
          tdp->next = by_producer[tdp->td_producer];
          by_producer[tdp->td_producer] = tdp;
        }
      tdp = next;
    }

  mr_td_t * root = NULL;
  int i;
  for (i = MR_TDP_LAST - 1; i >= 0; --i)
    for (tdp = by_producer[i]; tdp; )
      {
        mr_td_t * next = tdp->next;
        tdp->next = root;
        root = tdp;
        tdp = next;
      }
  return (root);
}

/**
 * Initializes the library on the first call: registers all types, resolves
 * the types of fields, builds the lookup tables and initializes union
 * discriminator overrides. Concurrent callers wait until the first one
 * finishes.
 */
inline void
mr_conf_init ()
{
  /*
    The flag is published with release and read with acquire: a thread that
    sees it set also sees the tables that the first thread built.
  */
  static bool initialized = false;
  static volatile _Atomic bool init_in_progress = false;

  if (__atomic_load_n (&initialized, __ATOMIC_ACQUIRE))
    return;

  if (!__atomic_test_and_set (&init_in_progress, __ATOMIC_RELAXED))
    {
      mr_ic_new (&mr_conf.var_types, mr_var_get_hash, mr_var_cmp, "mr_var_t", MR_IC_HASH, NULL);
      mr_ic_new (&mr_conf.enum_by_name, mr_ed_name_get_hash, mr_ed_name_cmp, "mr_ed_t", MR_IC_HASH, NULL);
      mr_ic_new (&mr_conf.type_by_name, mr_td_name_get_hash, mr_td_name_cmp, "mr_td_t", MR_IC_HASH, NULL);
      mr_ic_new (&mr_conf.field_by_name, mr_fd_name_get_hash, mr_fd_name_cmp, "mr_fd_t", MR_IC_HASH, NULL);
      mr_ic_new (&mr_conf.field_by_name_and_type, mr_fd_name_and_type_get_hash, mr_fd_name_and_type_cmp, "mr_fd_t", MR_IC_HASH, NULL);

      mr_dwarf_t * mr_dwarf;
      for (mr_dwarf = mr_conf.dwarf_list; mr_dwarf; mr_dwarf = mr_dwarf->next)
        {
          int i;
          for (i = 0; i < mr_dwarf->tdps_count; ++i)
            mr_add_type (mr_dwarf->tdps[i]);
          for (i = 0; i < mr_dwarf->vars_count; ++i)
            mr_ic_add (&mr_conf.var_types, mr_dwarf->vars[i]);
        }

      mr_conf.td_list = mr_sort_td (mr_conf.td_list);
      
      mr_td_t * tdp;
      for (tdp = mr_conf.td_list; tdp; tdp = tdp->next)
        {
          tdp->type.str = mr_skip_keywords (tdp->type.str);
          tdp->type.hash_value = 0;

          /* check whether this type is already in the list */
          if (NULL != mr_get_td_by_name_internal (tdp->type.str))
            continue; /* this type is already registered */

          mr_init_struct (tdp);
          mr_init_enum (tdp);
          mr_init_func (tdp);
          mr_ic_add (&mr_conf.type_by_name, tdp);
        }

      for (tdp = mr_conf.td_list; tdp; tdp = tdp->next)
        {
          if (tdp != mr_get_td_by_name_internal (tdp->type.str))
            continue; /* this type is a duplicate */

          mr_detect_func_args_types (tdp);
          mr_detect_struct_fields (tdp);
          mr_td_detect_res_size (tdp);
          mr_register_type_pointer (tdp);
          mr_validate_td (tdp);
        }

      for (tdp = mr_conf.td_list; tdp; tdp = tdp->next)
        {
          if (tdp != mr_get_td_by_name_internal (tdp->type.str))
            continue; /* this type is a duplicate */

          mr_type_is_union_discriminator (tdp);
          mr_augment_fields (tdp);
        }
      mr_udo_init ();

      __atomic_store_n (&initialized, true, __ATOMIC_RELEASE);
    }
  while (!__atomic_load_n (&initialized, __ATOMIC_ACQUIRE));
}

/**
 * Helper function for serialization macroses. Detects mr_type for enums, structures and unions.
 * Enums are detected at compile time as integers, and structures & unions as MR_TYPE_NONE
 *
 * @param fdp pointer on field descriptor
 */
void
mr_detect_type (mr_fd_t * fdp)
{
  mr_conf_init ();
  mr_fd_detect_field_type (fdp);
  
  if (fdp->stype.tdp)
    fdp->name.str = fdp->stype.tdp->type.str;
  
  mr_validate_stype (&fdp->stype);
}

/**
 * Hash function for a lookup of variable types by file and variable name.
 * @param x variable descriptor
 * @param context unused
 * @return hash value of the file name and variable name
 */
mr_hash_value_t
mr_var_get_hash (mr_ptr_t x, const void * context)
{
  mr_var_t * x_ = x.ptr;
  return (mr_hash_str (x_->filename) + mr_hash_str (x_->varname));
}

/**
 * Compares variable descriptors by file name and then by variable name.
 * @param x variable descriptor
 * @param y another variable descriptor
 * @param context unused
 * @return comparation sign
 */
int
mr_var_cmp (const mr_ptr_t x, const mr_ptr_t y, const void * context)
{
  const mr_var_t * x_ = x.ptr;
  const mr_var_t * y_ = y.ptr;
  int cmp = strcmp (x_->filename, y_->filename);
  if (cmp)
    return (cmp);
  return (strcmp (x_->varname, y_->varname));
}

/**
 * Finds the type of a variable from the DWARF information.
 * @param filename name of the source file of the variable
 * @param varname name of the variable
 * @return type name or NULL if the variable is unknown
 */
char *
mr_ptr_detect_type (char * filename, char * varname, ...)
{
  mr_conf_init ();

  mr_var_t mr_var = { .filename = filename, .varname = varname, };
  mr_ptr_t * find = mr_ic_find (&mr_conf.var_types, &mr_var);
  if (NULL == find)
    return (NULL);
  mr_var_t * var = find->ptr;
  return (var->type);
}

/**
 * Converts a string to an unsigned integer of maximum width, like strtoull.
 * A leading minus negates the value. A value that does not fit the type sets
 * errno to ERANGE, and the maximal value is returned; errno is unchanged otherwise.
 * @param str string to convert
 * @param endptr receives the end of the parsed number, may be NULL
 * @param base base of the number, 0 to detect it from the prefix
 * @return parsed value
 */
mr_uintmax_t
mr_strtouintmax (char * str, char ** endptr, int base)
{
  const mr_uintmax_t max = ~(mr_uintmax_t)0;
  mr_uintmax_t acc = 0;
  bool overflow = false;
  char * s = str;

  while (isspace ((unsigned char)s[0]))
    ++s;

  bool neg = (s[0] == '-');

  if ((s[0] == '+') || (s[0] == '-'))
    ++s;

  if (!isdigit ((unsigned char)*s))
    s = str;
  else
    {
      if (((base == 0) || (base == 16)) &&
          (s[0] == '0') && ((s[1] == 'x') || (s[1] == 'X')))
        {
          s += 2;
          base = 16;
        }
      if (base == 0)
        base = (s[0] == '0') ? 8 : 10;

      for ( ; ; ++s)
        {
          unsigned int c = (unsigned char)s[0];

          if (isdigit (c))
            c -= '0';
          else if (isalpha (c))
            c -= isupper (c) ? 'A' - 10 : 'a' - 10;
          else
            break;

          if (c >= base)
            break;

          if (acc > (max - c) / base)
            overflow = true;
          else
            acc = acc * base + c;
        }

      if (overflow)
        {
          errno = ERANGE;
          acc = max;
        }
      else if (neg)
        acc = -acc;
    }

  if (endptr != NULL)
    *endptr = s;

  return (acc);
}

/**
 * Parses the node index of a reference annotation (ref_idx, ref, ref_content).
 * Signs are not accepted, and an index that does not fit mr_idx_t is rejected
 * instead of being cut to its low bits.
 * @param str string to parse
 * @param endptr receives the end of the parsed number, may be NULL
 * @param idx receives the index
 * @return status, failure if there is no number or it is out of range
 */
mr_status_t
mr_parse_idx (char * str, char ** endptr, mr_idx_t * idx)
{
  char * s = str;
  while (isspace ((unsigned char)*s))
    ++s;
  if (!isdigit ((unsigned char)*s))
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_READ_REF, str);
      return (MR_FAILURE);
    }

  int saved_errno = errno;
  errno = 0;
  mr_uintmax_t value = mr_strtouintmax (s, endptr, 0);
  bool overflow = (ERANGE == errno) || (value > (mr_idx_t)-1);
  errno = saved_errno;
  if (overflow)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_READ_REF, str);
      return (MR_FAILURE);
    }
  *idx = value;
  return (MR_SUCCESS);
}

/**
 * Read into newly allocated string one xml object.
 * @param fd file descriptor
 * @return Newly allocated string with xml or NULL in case of any errors
 */
char *
mr_read_xml_doc (FILE * fd)
{
  int size, max_size;
  char * str;
  char c_ = 0;
  int opened_tags = 0;
  int tags_to_close = -1;
  int count = 2;

  max_size = 2 * 1024; /* initial string size */
  str = (char*)MR_CALLOC (max_size, sizeof (*str));
  if (NULL == str)
    {
      MR_MESSAGE (MR_LL_FATAL, MR_MESSAGE_OUT_OF_MEMORY);
      return (NULL);
    }
  size = -1;

  for (;;)
    {
      int c = fgetc (fd);
      if ((c == EOF) || (c == 0))
        {
          MR_MESSAGE (MR_LL_WARN, MR_MESSAGE_UNEXPECTED_END);
          MR_FREE (str);
          return (NULL);
        }

      str[++size] = c;
      if (size == max_size - 1)
        {
          void * str_;
          max_size <<= 1; /* double input bufer size */
          str_ = MR_REALLOC (str, max_size);
          if (NULL == str_)
            {
              MR_MESSAGE (MR_LL_FATAL, MR_MESSAGE_OUT_OF_MEMORY);
              MR_FREE (str);
              return (NULL);
            }
          str = (char*) str_;
        }

      if ((0 == opened_tags) && !(('<' == c) || isspace (c)))
        {
          MR_MESSAGE (MR_LL_WARN, MR_MESSAGE_UNEXPECTED_DATA);
          MR_FREE (str);
          return (NULL);
        }

      if ('<' == c)
        opened_tags += 2;
      if (('/' == c_) && ('>' == c))
        tags_to_close = -2;
      if (('?' == c_) && ('>' == c))
        tags_to_close = -2;
      if (('<' == c_) && ('/' == c))
        tags_to_close = -3;
      if ('>' == c)
        {
          opened_tags += tags_to_close;
          tags_to_close = -1;
          if (opened_tags < 0)
            {
              MR_MESSAGE (MR_LL_WARN, MR_MESSAGE_UNBALANCED_TAGS);
              MR_FREE (str);
              return (NULL);
            }
          if (0 == opened_tags)
            if (0 == --count)
              {
                str[++size] = 0;
                return (str);
              }
        }
      if (!isspace (c))
        c_ = c;
    }
}
