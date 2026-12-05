/* -*- C -*- */
/* This file is a part of Metaresc project */
/*
  Deserialization hardening tests for the XDR loader.

  The round-trip tests only ever feed the loader data that the library
  itself produced, so they never exercise the loader against a crafted
  stream. These tests hand-build hostile XDR streams and check that the
  loader rejects them (returns MR_FAILURE): streams whose embedded
  length/count fields exceed the capacity of the destination field, which
  would overflow the fixed-size destination buffer, and streams with
  pointer flags that XDR save never writes.

  Stream layout for a struct with a single leading array field is just
  the field's own encoding (XDR has no per-struct/per-field framing):
    - char[N]  : [uint32 BE str_len][str_len payload bytes]
    - int32[N] : [uint32 BE byte_size][byte_size payload bytes]
  Multi-byte integers are big-endian and opaque data is padded to 4-byte
  XDR units, so all crafted lengths below are multiples of 4.
*/

#include <check.h>
#include <complex.h>
#include <netinet/in.h>
#include <metaresc.h>
#include <mr_save.h>
#include <regression.h>

#ifdef HAVE_RPC_TYPES_H

/* A char-array typedef is detected as MR_TYPE_CHAR_ARRAY (serialized as a
   length-prefixed string, decoded by xdr_char_array_), unlike a plain
   char[] field which is a generic MR_TYPE_ARRAY decoded by xdr_load_array. */
typedef char char_array_t[8];
TYPEDEF_STRUCT (hostile_char_array_t, (char_array_t, str));
TYPEDEF_STRUCT (hostile_int_array_t, (int32_t, arr, [4]));

/* Build a stream with the library's own XDR resizable-array encoder: a
   32-bit header equal to payload_len (read back by the loader as a string
   length or an array's byte size) followed by payload_len filler bytes,
   encoded exactly as the loader reads them. The header is written with
   xdr_uint32_t because the on-wire protocol is defined in terms of
   uint32_t, not a system-dependent u_int.
   Designed for small payloads that fit on the stack. The caller frees
   ra.data.ptr with MR_FREE. */
static mr_rarray_t
encode_hostile_stream (uint32_t payload_len)
{
  XDR xdrs;
  mr_rarray_t ra = { .type = "uint8_t" };
  char payload[512];
  ck_assert_msg (payload_len <= sizeof (payload), "payload does not fit on the stack buffer");
  memset (payload, 'A', payload_len);

  mr_xdrra_create (&xdrs, &ra, XDR_ENCODE);
  ck_assert_msg (xdr_uint32_t (&xdrs, &payload_len), "failed to encode header");
  ck_assert_msg (xdr_opaque (&xdrs, payload, payload_len), "failed to encode payload");

  ck_assert_ptr_nonnull (ra.data.ptr);
  return (ra);
}

/* Sanity: a well-formed stream for each type still loads. This guards
   against the bound checks rejecting legitimate input. */
START_TEST (valid_char_array_roundtrips)
{
  hostile_char_array_t orig = { .str = "hello" };
  mr_rarray_t ra = MR_SAVE_XDR_RA (hostile_char_array_t, &orig);

  hostile_char_array_t restored;
  memset (&restored, 0, sizeof (restored));
  mr_status_t status = MR_LOAD_XDR_RA (hostile_char_array_t, &ra, &restored);

  ck_assert_msg (MR_SUCCESS == status, "valid char array failed to load");
  ck_assert_msg (0 == strcmp (restored.str, orig.str), "restored value mismatched");

  MR_FREE (ra.data.ptr);
} END_TEST

START_TEST (valid_int_array_roundtrips)
{
  hostile_int_array_t orig;
  memset (&orig, 0x55, sizeof (orig));
  mr_rarray_t ra = MR_SAVE_XDR_RA (hostile_int_array_t, &orig);

  hostile_int_array_t restored;
  memset (&restored, 0, sizeof (restored));
  mr_status_t status = MR_LOAD_XDR_RA (hostile_int_array_t, &ra, &restored);

  ck_assert_msg (MR_SUCCESS == status, "valid int array failed to load");
  ck_assert_msg (0 == memcmp (orig.arr, restored.arr, sizeof (orig.arr)), "restored value mismatched");

  MR_FREE (ra.data.ptr);
} END_TEST

/* A string length one byte past the declared char[8]; without the bound
   check xdr_opaque would write that byte past the inline buffer. */
START_TEST (oversized_char_array_rejected)
{
  hostile_char_array_t restored;
  mr_rarray_t ra = encode_hostile_stream (sizeof (restored.str) + sizeof (restored.str[0]));
  memset (&restored, 0, sizeof (restored));
  mr_status_t status = MR_LOAD_XDR_RA (hostile_char_array_t, &ra, &restored);

  ck_assert_msg (MR_SUCCESS != status, "oversized char array length was not rejected");

  MR_FREE (ra.data.ptr);
} END_TEST

/* A byte size one element past the declared int32[4]; without the bound
   check the loader would write a fifth element past the inline buffer. */
START_TEST (oversized_int_array_rejected)
{
  hostile_int_array_t restored;
  mr_rarray_t ra = encode_hostile_stream (sizeof (restored.arr) + sizeof (restored.arr[0]));
  memset (&restored, 0, sizeof (restored));
  mr_status_t status = MR_LOAD_XDR_RA (hostile_int_array_t, &ra, &restored);

  ck_assert_msg (MR_SUCCESS != status, "oversized int array count was not rejected");

  MR_FREE (ra.data.ptr);
} END_TEST

/*
  A string and a pointer start with a byte of flags (an XDR unit of 4 bytes).
  The stream below has flags for both fields, followed by a reference index
  if a flag says that the node is a reference.
*/
TYPEDEF_STRUCT (hostile_flags_t, (char *, str), (int32_t *, ptr));

static mr_status_t
load_with_flags (uint32_t str_flags, uint32_t ptr_flags)
{
  XDR xdrs;
  mr_rarray_t ra = { .type = "uint8_t" };
  uint32_t ref_idx = 1;

  mr_xdrra_create (&xdrs, &ra, XDR_ENCODE);
  ck_assert (xdr_uint32_t (&xdrs, &str_flags)); /* the same encoding as xdr_uint8_t */
  if (str_flags & (MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE))
    ck_assert (xdr_uint32_t (&xdrs, &ref_idx));
  ck_assert (xdr_uint32_t (&xdrs, &ptr_flags));
  if (ptr_flags & (MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE))
    ck_assert (xdr_uint32_t (&xdrs, &ref_idx));

  hostile_flags_t restored;
  memset (&restored, 0, sizeof (restored));
  mr_status_t status = MR_LOAD_XDR_RA (hostile_flags_t, &ra, &restored);
  if (MR_SUCCESS == status)
    MR_FREE_RECURSIVELY (hostile_flags_t, &restored);
  MR_FREE (ra.data.ptr);
  return (status);
}

START_TEST (unexpected_flags_rejected)
{
  ck_assert_msg (MR_SUCCESS == load_with_flags (MR_IS_NULL, MR_IS_NULL), "NULL fields failed to load");
  ck_assert_msg (MR_SUCCESS == load_with_flags (MR_IS_NULL | MR_IS_UNNAMED, MR_IS_NULL | MR_IS_REFERENCED),
                 "flags that XDR save writes failed to load");
  ck_assert_msg (MR_FAILURE == load_with_flags (MR_IS_NULL | 0x80, MR_IS_NULL), "unknown flag of a string was accepted");
  ck_assert_msg (MR_FAILURE == load_with_flags (MR_IS_NULL, MR_IS_NULL | 0x80), "unknown flag of a pointer was accepted");
  ck_assert_msg (MR_FAILURE == load_with_flags (MR_IS_NULL | MR_IS_TYPED, MR_IS_NULL), "MR_IS_TYPED was accepted");
  ck_assert_msg (MR_FAILURE == load_with_flags (MR_IS_NULL, MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE),
                 "both reference flags were accepted");
} END_TEST

/*
  A pointer on a char array type with a descriptor has elements of a fixed
  size in the block of the pointer. Each element is encoded as a string:
  [uint32 str_len][str_len payload bytes padded to 4]. The stream of
  hostile_ca_ptr_t is the flags of the pointer, the size of the block in
  bytes, the elements and the count field.
*/
typedef char hostile_ca4_t[4];
MR_TYPEDEF_DESC_BI (hostile_ca4_t);
TYPEDEF_STRUCT (hostile_ca_ptr_t,
                (hostile_ca4_t *, p, , "pointer on char arrays", { "n" }, "count_field_name"),
                (int32_t, n));

static mr_status_t
load_ca_ptr (uint32_t block_size, char * first, uint32_t first_len, char * second, uint32_t second_len, int32_t n)
{
  XDR xdrs;
  mr_rarray_t ra = { .type = "uint8_t" };
  uint32_t flags = 0;

  mr_xdrra_create (&xdrs, &ra, XDR_ENCODE);
  ck_assert (xdr_uint32_t (&xdrs, &flags));
  ck_assert (xdr_uint32_t (&xdrs, &block_size));
  ck_assert (xdr_uint32_t (&xdrs, &first_len));
  ck_assert (xdr_opaque (&xdrs, first, first_len));
  ck_assert (xdr_uint32_t (&xdrs, &second_len));
  ck_assert (xdr_opaque (&xdrs, second, second_len));
  ck_assert (xdr_int32_t (&xdrs, &n));

  hostile_ca_ptr_t restored;
  memset (&restored, 0, sizeof (restored));
  mr_status_t status = MR_LOAD_XDR_RA (hostile_ca_ptr_t, &ra, &restored);
  if (MR_SUCCESS == status)
    {
      ck_assert_msg ((0 == strcmp (restored.p[0], first)) && (0 == strcmp (restored.p[1], second)),
                     "wrong elements loaded");
      MR_FREE_RECURSIVELY (hostile_ca_ptr_t, &restored);
    }
  MR_FREE (ra.data.ptr);
  return (status);
}

START_TEST (char_array_pointer_elements)
{
  hostile_ca_ptr_t orig = { .p = (hostile_ca4_t[]){ "ab", "cde" }, .n = 2 };
  ASSERT_SAVE_LOAD (XDR, hostile_ca_ptr_t, &orig);

  ck_assert_msg (MR_SUCCESS == load_ca_ptr (8, "ab", sizeof ("ab"), "cde", sizeof ("cde"), 2),
                 "valid pointer on char arrays failed to load");
  ck_assert_msg (MR_FAILURE == load_ca_ptr (8, "ab", sizeof ("ab"), "abcdefg", sizeof ("abcdefg"), 2),
                 "second element longer than its type was accepted");
  ck_assert_msg (MR_FAILURE == load_ca_ptr (8, "abcdefg", sizeof ("abcdefg"), "ab", sizeof ("ab"), 2),
                 "first element longer than its type was accepted");
  ck_assert_msg (MR_FAILURE == load_ca_ptr (8, "ab", sizeof ("ab"), "cd", sizeof ("cd"), 3),
                 "count field larger than the loaded elements was accepted");
} END_TEST

/*
  Opaque data of a length that is not a multiple of 4 is followed by padding,
  which starts at a position that is not aligned in the buffer of the stream.
*/
TYPEDEF_STRUCT (odd_string_t, (char *, str), (int32_t, value));

START_TEST (odd_length_string_roundtrips)
{
  odd_string_t orig = { .str = "abc", .value = 7 };
  ASSERT_SAVE_LOAD (XDR, odd_string_t, &orig);
} END_TEST

/*
  The discriminator of a union is saved as a string: flags, then a length and
  the characters unless the flags say NULL.
*/
TYPEDEF_UNION (hostile_iu_t, (int32_t, i), (float, f));
TYPEDEF_STRUCT (hostile_union_t, (hostile_iu_t, u));

static long live_allocations = 0;
/* blocks that grow from NULL, as strings of a stream do */
static long new_blocks = 0;
static void * (*saved_calloc) (const char *, const char *, int, size_t, size_t);
static void * (*saved_realloc) (const char *, const char *, int, void *, size_t);
static void (*saved_free) (const char *, const char *, int, void *);

static void *
counting_calloc (const char * filename, const char * function, int line, size_t count, size_t size)
{
  void * ptr = saved_calloc (filename, function, line, count, size);
  if (ptr)
    ++live_allocations;
  return (ptr);
}

static void *
counting_realloc (const char * filename, const char * function, int line, void * old, size_t size)
{
  void * ptr = saved_realloc (filename, function, line, old, size);
  if (ptr && !old)
    {
      ++live_allocations;
      ++new_blocks;
    }
  return (ptr);
}

static void
counting_free (const char * filename, const char * function, int line, void * ptr)
{
  if (ptr)
    --live_allocations;
  saved_free (filename, function, line, ptr);
}

/* loads a union with a crafted discriminator and returns the number of allocations left behind */
static long
load_union_discriminator (mr_status_t expected, uint32_t flags, uint32_t length, char * name, bool with_value)
{
  XDR xdrs;
  mr_rarray_t ra = { .type = "uint8_t" };
  mr_xdrra_create (&xdrs, &ra, XDR_ENCODE);
  ck_assert_msg (xdr_uint32_t (&xdrs, &flags), "failed to encode flags");
  if (!(flags & MR_IS_NULL))
    ck_assert_msg (xdr_uint32_t (&xdrs, &length), "failed to encode length");
  if (name)
    ck_assert_msg (xdr_opaque (&xdrs, name, strlen (name)), "failed to encode name");
  int32_t value = 5;
  if (with_value)
    ck_assert_msg (xdr_int32_t (&xdrs, &value), "failed to encode value");

  hostile_union_t x;
  memset (&x, 0, sizeof (x));
  live_allocations = 0;
  new_blocks = 0;
  saved_calloc = mr_conf.mr_mem.calloc;
  saved_realloc = mr_conf.mr_mem.realloc;
  saved_free = mr_conf.mr_mem.free;
  mr_conf.mr_mem.calloc = counting_calloc;
  mr_conf.mr_mem.realloc = counting_realloc;
  mr_conf.mr_mem.free = counting_free;
  mr_status_t status = MR_LOAD_XDR_RA (hostile_union_t, &ra, &x);
  mr_conf.mr_mem.calloc = saved_calloc;
  mr_conf.mr_mem.realloc = saved_realloc;
  mr_conf.mr_mem.free = saved_free;

  ck_assert_msg (expected == status, "load of discriminator '%s' returned %d", name ? name : "NULL", status);
  if (MR_SUCCESS == status)
    ck_assert_msg (5 == x.u.i, "wrong value of the union");
  MR_FREE (ra.data.ptr);
  return (live_allocations);
}

START_TEST (union_discriminator_freed) {
  /* the first load initializes the library and allocates its descriptors */
  load_union_discriminator (MR_SUCCESS, 0, 1, "i", true);
  /* a NULL discriminator is rejected before a name is read */
  ck_assert_msg (0 == load_union_discriminator (MR_FAILURE, MR_IS_NULL, 0, NULL, false), "NULL discriminator leaked");
  long blocks_without_name = new_blocks;
  ck_assert_msg (0 == load_union_discriminator (MR_SUCCESS, 0, 1, "i", true), "valid discriminator leaked");
  /* the unions of this test have no strings */
  ck_assert_msg (blocks_without_name == new_blocks, "a discriminator of a union was allocated");
  ck_assert_msg (0 == load_union_discriminator (MR_FAILURE, 0, 8, NULL, false), "truncated discriminator leaked");
  ck_assert_msg (0 == load_union_discriminator (MR_FAILURE, 0, 1, "x", true), "unknown discriminator leaked");
  /* names of branches are read to a buffer on the stack, longer names are rejected */
  ck_assert_msg (0 == load_union_discriminator (MR_FAILURE, 0, 8, "iiiiiiii", true), "long discriminator leaked");
  ck_assert_msg (0 == load_union_discriminator (MR_FAILURE, 0, UINT32_MAX, "i", true), "huge discriminator leaked");
} END_TEST

TYPEDEF_STRUCT (hostile_branch_with_a_name_that_is_longer_than_names_of_all_builtin_types_t,
                (int32_t, x));
TYPEDEF_STRUCT (hostile_ptr_t,
                (mr_ptr_t, ptr, , "ptr_type"),
                (char *, ptr_type));

START_TEST (long_name_of_registered_pointer_branch) {
  /* types are added to the union mr_ptr_t on registration, their names may be the longest ones */
  hostile_branch_with_a_name_that_is_longer_than_names_of_all_builtin_types_t value = { .x = 7 };
  hostile_ptr_t orig = { .ptr.ptr = &value, .ptr_type = "hostile_branch_with_a_name_that_is_longer_than_names_of_all_builtin_types_t" };
  mr_rarray_t ra = MR_SAVE_XDR_RA (hostile_ptr_t, &orig);
  hostile_ptr_t x;
  ck_assert_msg (MR_SUCCESS == MR_LOAD_XDR_RA (hostile_ptr_t, &ra, &x), "load failed");
  ck_assert_msg ((NULL != x.ptr.ptr) && (7 == ((hostile_branch_with_a_name_that_is_longer_than_names_of_all_builtin_types_t*)x.ptr.ptr)->x), "wrong value");
  MR_FREE_RECURSIVELY (hostile_ptr_t, &x);
  MR_FREE (ra.data.ptr);
} END_TEST

TYPEDEF_STRUCT (hostile_string_t, (char *, str));

/* loads a string from the given words of a stream, which must fail, and returns the number of new blocks */
static long
load_truncated_string (int count, uint32_t * words)
{
  XDR xdrs;
  mr_rarray_t ra = { .type = "uint8_t" };
  int i;
  mr_xdrra_create (&xdrs, &ra, XDR_ENCODE);
  for (i = 0; i < count; ++i)
    ck_assert_msg (xdr_uint32_t (&xdrs, &words[i]), "failed to encode a word");

  hostile_string_t x;
  new_blocks = 0;
  saved_realloc = mr_conf.mr_mem.realloc;
  mr_conf.mr_mem.realloc = counting_realloc;
  mr_status_t status = MR_LOAD_XDR_RA (hostile_string_t, &ra, &x);
  mr_conf.mr_mem.realloc = saved_realloc;

  ck_assert_msg (MR_FAILURE == status, "load succeeded");
  MR_FREE (ra.data.ptr);
  return (new_blocks);
}

START_TEST (string_length_that_wraps_rejected) {
  /* the length plus a terminating zero wraps around to an empty block */
  uint32_t words[] = { 0 /* flags */, UINT32_MAX /* length */, };
  /* the first load initializes the library, its allocations are not counted */
  load_truncated_string (2, words);
  /* a stream without a length fails before the string */
  long blocks_without_string = load_truncated_string (1, words);
  ck_assert_msg (blocks_without_string == load_truncated_string (2, words), "a block was allocated for the string");
} END_TEST

/*
  A length or a size in the stream comes before the data. The loader allocates
  only as much as the stream has data, so a short stream with a huge size does
  not allocate gigabytes.
*/
typedef char hostile_dyn_t[4]; /* no descriptor: a pointer on it is a dynamic string */
TYPEDEF_STRUCT (hostile_alloc_string_t, (char *, str));
TYPEDEF_STRUCT (hostile_alloc_ints_t, (int32_t *, ptr, , , { "count" }, "count_field_name"), (int, count));
TYPEDEF_STRUCT (hostile_alloc_bytes_t, (uint8_t *, ptr, , , { "count" }, "count_field_name"), (int, count));
TYPEDEF_STRUCT (hostile_alloc_dyn_t, (hostile_dyn_t *, ptr));

static size_t largest_allocation = 0;
static void * (*recorded_calloc) (const char *, const char *, int, size_t, size_t);
static void * (*recorded_realloc) (const char *, const char *, int, void *, size_t);

static void *
recording_calloc (const char * filename, const char * function, int line, size_t count, size_t size)
{
  if (count * size > largest_allocation)
    largest_allocation = count * size;
  return (recorded_calloc (filename, function, line, count, size));
}

static void *
recording_realloc (const char * filename, const char * function, int line, void * ptr, size_t size)
{
  if (size > largest_allocation)
    largest_allocation = size;
  return (recorded_realloc (filename, function, line, ptr, size));
}

/* encodes the given 32-bit words */
static mr_rarray_t
encode_words (int count, uint32_t * words)
{
  XDR xdrs;
  mr_rarray_t ra = { .type = "uint8_t" };
  int i;
  mr_xdrra_create (&xdrs, &ra, XDR_ENCODE);
  for (i = 0; i < count; ++i)
    ck_assert_msg (xdr_uint32_t (&xdrs, &words[i]), "failed to encode a word");
  return (ra);
}

#define ASSERT_ALLOCATION_BOUNDED(TYPE, ...) ({                         \
      uint32_t words[] = { __VA_ARGS__ };                               \
      mr_rarray_t ra = encode_words (sizeof (words) / sizeof (words[0]), words); \
      TYPE x;                                                           \
      memset (&x, 0, sizeof (x));                                       \
      largest_allocation = 0;                                           \
      recorded_calloc = mr_conf.mr_mem.calloc;                          \
      recorded_realloc = mr_conf.mr_mem.realloc;                        \
      mr_conf.mr_mem.calloc = recording_calloc;                         \
      mr_conf.mr_mem.realloc = recording_realloc;                       \
      mr_status_t status = MR_LOAD_XDR_RA (TYPE, &ra, &x);              \
      mr_conf.mr_mem.calloc = recorded_calloc;                          \
      mr_conf.mr_mem.realloc = recorded_realloc;                        \
      ck_assert_msg (MR_FAILURE == status, "truncated " #TYPE " was loaded"); \
      /* a chunk of a stream of unknown length, not gigabytes */       \
      ck_assert_msg (largest_allocation < (2 << 20), "a stream of %zu bytes allocated %zu bytes for " #TYPE, \
                     (size_t)ra.MR_SIZE, largest_allocation);           \
      MR_FREE (ra.data.ptr);                                            \
    })

START_TEST (allocation_bounded_by_stream)
{
  /* flags, then the size of the data, then nothing */
  ASSERT_ALLOCATION_BOUNDED (hostile_alloc_string_t, 0, 0xFFFFFFF0);
  ASSERT_ALLOCATION_BOUNDED (hostile_alloc_ints_t, 0, 0xFFFFFFFC);
  ASSERT_ALLOCATION_BOUNDED (hostile_alloc_bytes_t, 0, 0xFFFFFFFC);
  /* a dynamic string has a single element with its own length */
  ASSERT_ALLOCATION_BOUNDED (hostile_alloc_dyn_t, 0, 1, 0xFFFFFFF0);
  /* the size of the block of a dynamic string is ignored, the element is not allocated with it */
  ASSERT_ALLOCATION_BOUNDED (hostile_alloc_dyn_t, 0, 0x10000000);
} END_TEST

/* a pointer starts with its flags and the size of its block in bytes, the elements follow */
TYPEDEF_STRUCT (hostile_block_t, (int32_t *, ptr));

static mr_status_t
load_block (int count, uint32_t * words)
{
  mr_rarray_t ra = encode_words (count, words);
  hostile_block_t x;
  memset (&x, 0, sizeof (x));
  mr_status_t status = MR_LOAD_XDR_RA (hostile_block_t, &ra, &x);
  if (MR_SUCCESS == status)
    {
      ck_assert_msg ((NULL != x.ptr) && (5 == *x.ptr), "a loaded pointer has no element with the value of the stream");
      MR_FREE_RECURSIVELY (hostile_block_t, &x);
    }
  MR_FREE (ra.data.ptr);
  return (status);
}

#define LOAD_BLOCK(...) ({                                              \
      uint32_t words[] = { __VA_ARGS__ };                               \
      load_block (sizeof (words) / sizeof (words[0]), words);           \
    })

START_TEST (partial_element_rejected)
{
  ck_assert_msg (MR_SUCCESS == LOAD_BLOCK (0, sizeof (int32_t), 5), "block of one element failed to load");
  ck_assert_msg (MR_FAILURE == LOAD_BLOCK (0, 0), "empty block was accepted");
  ck_assert_msg (MR_FAILURE == LOAD_BLOCK (0, sizeof (int32_t) - 1), "block smaller than an element was accepted");
  ck_assert_msg (MR_FAILURE == LOAD_BLOCK (0, sizeof (int32_t) + 2, 5), "block with a part of an element was accepted");
} END_TEST

/* blocks larger than the chunk that the loader allocates ahead still load */
TYPEDEF_STRUCT (big_element_t,
                (int32_t, value),
                (char *, name),
                (int32_t *, other, , "points to the value of another element"));
TYPEDEF_STRUCT (big_block_t,
                (big_element_t *, elements, , , { "count" }, "count_field_name"),
                (int, count),
                (char *, text),
                (uint8_t *, bytes, , , { "bytes_count" }, "count_field_name"),
                (int, bytes_count));

START_TEST (big_blocks_roundtrip)
{
  /* the elements and the text are larger than the chunk that a stream of unknown length allocates */
  enum { COUNT = 100000, TEXT = 1500000 };
  big_block_t orig = { .count = COUNT, .bytes_count = TEXT };
  int i;

  orig.elements = MR_CALLOC (COUNT, sizeof (orig.elements[0]));
  orig.text = MR_CALLOC (TEXT + 1, sizeof (char));
  orig.bytes = MR_CALLOC (TEXT, sizeof (uint8_t));
  ck_assert_msg (orig.elements && orig.text && orig.bytes, "out of memory");
  for (i = 0; i < COUNT; ++i)
    {
      orig.elements[i].value = i;
      orig.elements[i].name = (i % 2) ? "odd" : "even";
      orig.elements[i].other = &orig.elements[(i * 7919) % COUNT].value;
    }
  for (i = 0; i < TEXT; ++i)
    orig.bytes[i] = orig.text[i] = 'a' + i % 26;

  mr_rarray_t ra = MR_SAVE_XDR_RA (big_block_t, &orig);
  ck_assert_msg (ra.data.ptr != NULL, "save failed");
  big_block_t loaded;
  memset (&loaded, 0, sizeof (loaded));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_XDR_RA (big_block_t, &ra, &loaded), "load failed");
  ck_assert_msg (0 == MR_CMP_STRUCTS (big_block_t, &orig, &loaded), "loaded data differs");
  for (i = 0; i < COUNT; ++i)
    ck_assert_msg (loaded.elements[i].other == &loaded.elements[(i * 7919) % COUNT].value,
                   "reference of element %d points outside of the loaded block", i);

  MR_FREE_RECURSIVELY (big_block_t, &loaded);

  /* the length of a stream in a file is not known, so the blocks grow while they are read */
  FILE * file = tmpfile ();
  ck_assert_msg (file != NULL, "tmpfile failed");
  ck_assert_msg (ra.MR_SIZE == fwrite (ra.data.ptr, 1, ra.MR_SIZE, file), "write of the stream failed");
  rewind (file);
  XDR xdrs;
  xdrstdio_create (&xdrs, file, XDR_DECODE);
  memset (&loaded, 0, sizeof (loaded));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_XDR (big_block_t, &xdrs, &loaded), "load from a file failed");
  xdr_destroy (&xdrs);
  fclose (file);
  ck_assert_msg (0 == MR_CMP_STRUCTS (big_block_t, &orig, &loaded), "data loaded from a file differs");
  for (i = 0; i < COUNT; ++i)
    ck_assert_msg (loaded.elements[i].other == &loaded.elements[(i * 7919) % COUNT].value,
                   "reference of element %d loaded from a file points outside of the loaded block", i);
  MR_FREE_RECURSIVELY (big_block_t, &loaded);

  MR_FREE (ra.data.ptr);
  MR_FREE (orig.elements);
  MR_FREE (orig.text);
  MR_FREE (orig.bytes);
} END_TEST

/*
  The block of a dynamic string grows while the string is loaded, and the block
  of the elements of its pointer grows from nothing. A reference on the string
  must get the final address. Save does not write such references, so the stream
  is crafted: the flags and the size of the first pointer, the length and the
  characters of its string, then the second pointer with the index of the node
  of the string.
*/
TYPEDEF_STRUCT (hostile_dyn_refs_t, (hostile_dyn_t *, str), (hostile_dyn_t *, ref));

START_TEST (reference_on_dynamic_string)
{
  static char text[] = "a dynamic string that is much longer than the first byte of its block";
  /* nodes: 1 is the struct, 2 is str, 3 is the string, 4 is ref */
  uint32_t str_words[] = { 0, 1, sizeof (text) };
  uint32_t ref_words[] = { MR_IS_REFERENCE, 3 };
  XDR xdrs;
  mr_rarray_t ra = { .type = "uint8_t" };
  int i;

  mr_xdrra_create (&xdrs, &ra, XDR_ENCODE);
  for (i = 0; i < sizeof (str_words) / sizeof (str_words[0]); ++i)
    ck_assert (xdr_uint32_t (&xdrs, &str_words[i]));
  ck_assert (xdr_opaque (&xdrs, text, sizeof (text)));
  for (i = 0; i < sizeof (ref_words) / sizeof (ref_words[0]); ++i)
    ck_assert (xdr_uint32_t (&xdrs, &ref_words[i]));

  hostile_dyn_refs_t x;
  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_XDR_RA (hostile_dyn_refs_t, &ra, &x), "load failed");
  ck_assert_msg (x.str == x.ref, "the reference does not point on the string");
  ck_assert_msg (0 == strcmp ((char*)x.str, text), "wrong string");

  /* save writes a dynamic string as NULL, so MR_FREE_RECURSIVELY would not free it */
  MR_FREE (x.str);
  MR_FREE (ra.data.ptr);
} END_TEST

/*
  An allocator that never reuses memory: a block always moves when it is
  reallocated, and the old one is cleared. A node that was not moved with its
  block is noticed without a sanitizer, as the rollback of a failed load frees
  memory through the nodes. A size of a block precedes it.
*/
enum { ARENA_SIZE = 1 << 20, ARENA_ALIGN = 16 };
static char arena[ARENA_SIZE] __attribute__ ((aligned (16)));
static size_t arena_used = 0;
static long arena_blocks = 0;

static void *
arena_alloc (size_t size)
{
  size_t need = ARENA_ALIGN + (size + ARENA_ALIGN - 1) / ARENA_ALIGN * ARENA_ALIGN;
  ck_assert_msg (need <= ARENA_SIZE - arena_used, "arena is too small");
  char * header = &arena[arena_used];
  arena_used += need;
  *(size_t*)header = size;
  ++arena_blocks;
  return (&header[ARENA_ALIGN]);
}

static void
arena_free (const char * filename, const char * function, int line, void * ptr)
{
  if (NULL == ptr)
    return;
  ck_assert_msg (((char*)ptr > arena) && ((char*)ptr < &arena[ARENA_SIZE]), "free of a foreign block");
  size_t * size = (size_t*)((char*)ptr - ARENA_ALIGN);
  ck_assert_msg (SIZE_MAX != *size, "a block was freed twice");
  memset (ptr, 0, *size);
  *size = SIZE_MAX;
  --arena_blocks;
}

static void *
arena_calloc (const char * filename, const char * function, int line, size_t count, size_t size)
{
  return (arena_alloc (count * size));
}

static void *
arena_realloc (const char * filename, const char * function, int line, void * old, size_t size)
{
  void * ptr = arena_alloc (size);
  if (old)
    {
      size_t old_size = *(size_t*)((char*)old - ARENA_ALIGN);
      memcpy (ptr, old, MR_MIN (old_size, size));
      arena_free (filename, function, line, old);
    }
  return (ptr);
}

/* elements of nested pointers, so blocks of several levels move while a tree is loaded */
TYPEDEF_STRUCT (hostile_tree_t,
                (char *, name),
                (hostile_tree_t *, kids, , , { "kids_count" }, "count_field_name"),
                (int, kids_count),
                (int32_t *, first_value, , "points to the value of the first kid"),
                (int32_t, value));

enum { TREE_KIDS = 3, TREE_NODES = 1 + 3 + 9 + 27 };

static void
init_tree (hostile_tree_t * node, int depth, hostile_tree_t ** next_free)
{
  static int32_t value = 0;
  node->name = "node";
  node->value = ++value;
  if (0 == depth)
    return;
  node->kids = *next_free;
  node->kids_count = TREE_KIDS;
  node->first_value = &node->kids[0].value;
  *next_free += TREE_KIDS;
  int i;
  for (i = 0; i < TREE_KIDS; ++i)
    init_tree (&node->kids[i], depth - 1, next_free);
}

static void
check_references (hostile_tree_t * node)
{
  if (0 == node->kids_count)
    return;
  ck_assert_msg (node->first_value == &node->kids[0].value, "a reference points outside of the loaded block");
  int i;
  for (i = 0; i < node->kids_count; ++i)
    check_references (&node->kids[i]);
}

/* loads a tree with the allocator of the arena and frees it, returns the number of blocks left behind */
static long
load_tree (mr_rarray_t * ra, hostile_tree_t * orig, mr_status_t expected)
{
  mr_mem_t saved = mr_conf.mr_mem;
  memset (arena, 0, arena_used);
  arena_used = 0;
  arena_blocks = 0;
  mr_conf.mr_mem.calloc = arena_calloc;
  mr_conf.mr_mem.realloc = arena_realloc;
  mr_conf.mr_mem.free = arena_free;

  hostile_tree_t x;
  memset (&x, 0, sizeof (x));
  mr_status_t status = MR_LOAD_XDR_RA (hostile_tree_t, ra, &x);
  ck_assert_msg (expected == status, "load of %zd bytes returned %d", (ssize_t)ra->MR_SIZE, status);
  if (MR_SUCCESS == status)
    {
      ck_assert_msg (0 == MR_CMP_STRUCTS (hostile_tree_t, orig, &x), "loaded tree differs");
      check_references (&x);
      MR_FREE_RECURSIVELY (hostile_tree_t, &x);
    }

  mr_conf.mr_mem = saved;
  return (arena_blocks);
}

START_TEST (moved_blocks_freed_after_failure)
{
  static hostile_tree_t nodes[TREE_NODES];
  hostile_tree_t * next_free = &nodes[1];
  init_tree (&nodes[0], 3, &next_free);

  mr_rarray_t ra = MR_SAVE_XDR_RA (hostile_tree_t, &nodes[0]);
  ck_assert_msg (ra.data.ptr != NULL, "save failed");
  /* the first load initializes the library, it also compares and frees the tree */
  hostile_tree_t x;
  memset (&x, 0, sizeof (x));
  ck_assert_msg (MR_SUCCESS == MR_LOAD_XDR_RA (hostile_tree_t, &ra, &x), "load failed");
  ck_assert_msg (0 == MR_CMP_STRUCTS (hostile_tree_t, &nodes[0], &x), "loaded tree differs");
  MR_FREE_RECURSIVELY (hostile_tree_t, &x);

  ck_assert_msg (0 == load_tree (&ra, &nodes[0], MR_SUCCESS), "blocks of a loaded tree are left");

  /* a stream that ends anywhere, so the load fails with elements in blocks that have moved */
  ssize_t size = ra.MR_SIZE;
  for (ra.MR_SIZE = 0; ra.MR_SIZE < size; ra.MR_SIZE += BYTES_PER_XDR_UNIT)
    ck_assert_msg (0 == load_tree (&ra, &nodes[0], MR_FAILURE),
                   "%ld blocks are left after a load of %zd bytes of %zd", arena_blocks, (ssize_t)ra.MR_SIZE, size);

  MR_FREE (ra.data.ptr);
} END_TEST

typedef char reported_name_t[8];
TYPEDEF_ENUM (reported_color_t, REPORTED_RED, REPORTED_GREEN);
TYPEDEF_UNION (reported_union_t, (int32_t, i), (float, f));
TYPEDEF_FUNC (void, reported_func_t, (void));
/* every kind of value that XDR reads and writes */
TYPEDEF_STRUCT (reported_t,
                (reported_name_t, name),
                (char *, str),
                (char *, shared_str),
                (int8_t, i8),
                (uint64_t, u64),
                (mr_uint128_t, u128),
                (float, f),
                (double, d),
                (long double, ld),
                (complex float, cf),
                (complex double, cd),
                (complex long double, cld),
                (bool, b),
                (reported_color_t, color),
                (reported_union_t, u),
                (int, bits, : 3),
                (reported_func_t, func),
                (int32_t, arr, [3]),
                (int32_t *, ptr, , , { "count" }, "count_field_name"),
                (uint32_t, count),
                (int32_t *, ref),
                (void *, MR_OPAQUE_DATA, , , { "size" }, "size_field_name"),
                (uint32_t, size));

static int messages = 0;

static void
counting_msg_handler (const char * file_name, const char * func_name, int line, mr_log_level_t log_level, mr_message_id_t message_id, va_list args)
{
  ++messages;
}

/*
  An allocator that fails on request and remembers its blocks. Corrupted
  streams load any shape of references, so the loaded blocks are freed from
  this list.
*/
static long allocations_before_failure = -1;
static void * reported_blocks[1 << 10];
static size_t reported_count = 0;

static void
remember_block (void * old, void * ptr)
{
  size_t i;
  for (i = 0; i < reported_count; ++i)
    if (reported_blocks[i] == old)
      break;
  if (i == reported_count)
    {
      ck_assert_int_lt (reported_count, sizeof (reported_blocks) / sizeof (reported_blocks[0]));
      ++reported_count;
    }
  reported_blocks[i] = ptr;
}

static void *
failing_calloc (const char * filename, const char * function, int line, size_t count, size_t size)
{
  if (0 == allocations_before_failure--)
    return (NULL);
  void * ptr = saved_calloc (filename, function, line, count, size);
  if (ptr)
    remember_block (NULL, ptr);
  return (ptr);
}

static void *
failing_realloc (const char * filename, const char * function, int line, void * old, size_t size)
{
  if (0 == allocations_before_failure--)
    return (NULL);
  void * ptr = saved_realloc (filename, function, line, old, size);
  if (ptr)
    remember_block (old, ptr);
  return (ptr);
}

static void
forgetting_free (const char * filename, const char * function, int line, void * ptr)
{
  size_t i;
  for (i = 0; ptr && (i < reported_count); ++i)
    if (reported_blocks[i] == ptr)
      {
        reported_blocks[i] = reported_blocks[--reported_count];
        break;
      }
  saved_free (filename, function, line, ptr);
}

/* loads a stream and checks that a failed load reports a single error and a successful one nothing */
static mr_status_t
load_reported (mr_rarray_t * ra, char * what, size_t at)
{
  reported_t y;
  messages = 0;
  mr_status_t status = MR_LOAD_XDR_RA (reported_t, ra, &y);
  allocations_before_failure = -1;
  ck_assert_msg (messages == (MR_SUCCESS != status), "%d messages for a load with status %d, %s %zu", messages, (int)status, what, at);
  ck_assert_msg ((MR_SUCCESS == status) || (0 == reported_count), "%zu blocks are left after a failed load, %s %zu", reported_count, what, at);
  while (reported_count > 0)
    MR_FREE (reported_blocks[0]);
  return (status);
}

START_TEST (single_error_per_failed_call) {
  int32_t numbers[] = { 1, 2 };
  char opaque[] = { 1, 2, 3, 4, 5 };
  reported_t x = {
    .name = "name", .str = "string", .u128 = 1, .color = REPORTED_GREEN, .bits = 1,
    .ptr = numbers, .count = 2, .ref = &numbers[0], .MR_OPAQUE_DATA = opaque, .size = sizeof (opaque),
  };
  x.shared_str = x.str;

  mr_msg_handler_t save_msg_handler = mr_conf.msg_handler;
  mr_conf.msg_handler = counting_msg_handler;

  messages = 0;
  mr_rarray_t ra = MR_SAVE_XDR_RA (reported_t, &x);
  ck_assert_int_eq (messages, 0);

  saved_calloc = mr_conf.mr_mem.calloc;
  saved_realloc = mr_conf.mr_mem.realloc;
  saved_free = mr_conf.mr_mem.free;
  mr_conf.mr_mem.calloc = failing_calloc;
  mr_conf.mr_mem.realloc = failing_realloc;
  mr_conf.mr_mem.free = forgetting_free;
  ck_assert_int_eq (load_reported (&ra, "full stream", 0), MR_SUCCESS);
  size_t size = ra.MR_SIZE;

  /* truncated streams */
  for (ra.MR_SIZE = 0; ra.MR_SIZE < size; ra.MR_SIZE += BYTES_PER_XDR_UNIT)
    ck_assert_int_eq (load_reported (&ra, "truncated at", ra.MR_SIZE), MR_FAILURE);
  ra.MR_SIZE = size;

  /* corrupted streams, a load of some of them succeeds */
  size_t at;
  uint32_t values[] = { 0, 1, 3, 0x40, UINT32_MAX };
  for (at = 0; at < size; at += BYTES_PER_XDR_UNIT)
    {
      char * unit = (char*)ra.data.ptr + at;
      uint32_t saved_unit, i;
      memcpy (&saved_unit, unit, sizeof (saved_unit));
      for (i = 0; i < sizeof (values) / sizeof (values[0]); ++i)
        {
          uint32_t value = htonl (values[i]);
          memcpy (unit, &value, sizeof (value));
          load_reported (&ra, "corrupted at", at);
        }
      memcpy (unit, &saved_unit, sizeof (saved_unit));
    }

  /* streams that have no room for the data */
  char buffer[size];
  XDR xdrs;
  for (at = 0; at < size; at += BYTES_PER_XDR_UNIT)
    {
      xdrmem_create (&xdrs, buffer, at, XDR_ENCODE);
      messages = 0;
      ck_assert_int_eq (MR_SAVE_XDR (&xdrs, reported_t, &x), MR_FAILURE);
      ck_assert_msg (1 == messages, "%d messages for a save into %zu bytes", messages, at);
    }

  /* wrong direction of a stream and NULL pointers */
  reported_t y;
  xdrmem_create (&xdrs, buffer, size, XDR_DECODE);
  messages = 0;
  ck_assert_int_eq (MR_SAVE_XDR (&xdrs, reported_t, &x), MR_FAILURE);
  ck_assert_int_eq (messages, 1);
  xdrmem_create (&xdrs, buffer, size, XDR_ENCODE);
  messages = 0;
  ck_assert_int_eq (MR_LOAD_XDR (reported_t, &xdrs, &y), MR_FAILURE);
  ck_assert_int_eq (messages, 1);
  messages = 0;
  mr_rarray_t empty = MR_SAVE_XDR_RA (reported_t, (reported_t*)NULL);
  ck_assert_int_eq (messages, 1);
  MR_FREE (empty.data.ptr);

  /* comparison and hashing of NULL pointers report a single error */
  reported_t * null = NULL;
  messages = 0;
  ck_assert_int_eq (MR_CMP_STRUCTS (reported_t, null, null), 0);
  ck_assert_int_eq (messages, 1);
  messages = 0;
  ck_assert_int_gt (MR_CMP_STRUCTS (reported_t, &x, null), 0);
  ck_assert_int_eq (messages, 1);
  messages = 0;
  ck_assert_int_lt (MR_CMP_STRUCTS (reported_t, null, &x), 0);
  ck_assert_int_eq (messages, 1);
  messages = 0;
  ck_assert_int_eq (MR_HASH_STRUCT (reported_t, null), 0);
  ck_assert_int_eq (messages, 1);
  messages = 0;
  ck_assert_int_eq (MR_CMP_STRUCTS (reported_t, &x, &x), 0);
  ck_assert_int_eq (MR_HASH_STRUCT (reported_t, &x), MR_HASH_STRUCT (reported_t, &x));
  ck_assert_int_eq (messages, 0);

  /* a source of a save is evaluated once, an array is saved with all elements */
  int32_t pair[2] = { 3, 4 };
  int32_t * sources[] = { &pair[1], NULL };
  int next = 0;
  mr_rarray_t single = MR_SAVE_XDR_RA (int32_t, sources[next++]);
  ck_assert_int_eq (next, 1);
  MR_FREE (single.data.ptr);
  mr_rarray_t both = MR_SAVE_XDR_RA (pair);
  uint32_t words[] = { htonl (3), htonl (4) };
  ck_assert_int_eq (both.MR_SIZE, sizeof (words));
  ck_assert_int_eq (memcmp (both.data.ptr, words, sizeof (words)), 0);
  MR_FREE (both.data.ptr);
  ck_assert_int_eq (messages, 0);

  /* every allocation of a load and of a save fails in turn */
  long n;
  mr_status_t status = MR_FAILURE;
  for (n = 0; MR_SUCCESS != status; ++n)
    {
      allocations_before_failure = n;
      status = load_reported (&ra, "failed allocation", n);
    }
  status = MR_FAILURE;
  for (n = 0; MR_SUCCESS != status; ++n)
    {
      mr_rarray_t out = { .type = "uint8_t" };
      mr_xdrra_create (&xdrs, &out, XDR_ENCODE);
      messages = 0;
      allocations_before_failure = n;
      status = MR_SAVE_XDR (&xdrs, reported_t, &x);
      allocations_before_failure = -1;
      ck_assert_msg (messages == (MR_SUCCESS != status), "%d messages for a save with status %d, failed allocation %ld", messages, (int)status, n);
      MR_FREE (out.data.ptr);
      ck_assert_msg (0 == reported_count, "%zu blocks are left after a save, failed allocation %ld", reported_count, n);
    }

  mr_conf.mr_mem.calloc = saved_calloc;
  mr_conf.mr_mem.realloc = saved_realloc;
  mr_conf.mr_mem.free = saved_free;
  mr_conf.msg_handler = save_msg_handler;
  MR_FREE (ra.data.ptr);
} END_TEST

MAIN_TEST_SUITE ((valid_char_array_roundtrips, "valid char array round-trips"),
                 (reference_on_dynamic_string, "a reference on a dynamic string gets its final address"),
                 (odd_length_string_roundtrips, "strings of odd length round-trip through the stream in memory"),
                 (union_discriminator_freed, "a discriminator of a union is freed on every failure"),
                 (long_name_of_registered_pointer_branch, "a long name of a branch of mr_ptr_t loads"),
                 (allocation_bounded_by_stream, "a size in a short stream does not allocate memory the stream does not have"),
                 (big_blocks_roundtrip, "blocks larger than the chunk of the loader round-trip"),
                 (partial_element_rejected, "a block of a pointer holds whole elements"),
                 (single_error_per_failed_call, "a failed save or load reports a single error"),
                 (moved_blocks_freed_after_failure, "a failed load frees everything after blocks have moved"),
                 (char_array_pointer_elements, "elements of pointers on char arrays have a fixed size"),
                 (valid_int_array_roundtrips, "valid int array round-trips"),
                 (oversized_char_array_rejected, "oversized char array length rejected"),
                 (oversized_int_array_rejected, "oversized int array count rejected"),
                 (string_length_that_wraps_rejected, "a string length that wraps around is rejected"),
                 (unexpected_flags_rejected, "pointer flags that XDR save does not write are rejected")
                 );

#else /* HAVE_RPC_TYPES_H */

int main (int argc, char * argv[]) { return (0); }

#endif /* HAVE_RPC_TYPES_H */
