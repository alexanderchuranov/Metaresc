/* -*- C -*- */
/* I hate this bloody country. Smash. */
/* This file is a part of Metaresc project */

#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <rpc/types.h>
#include <rpc/xdr.h>
#include <netinet/in.h>
#ifdef HAVE_CONFIG_H
# include <mr_config.h>
#endif /* HAVE_CONFIG_H */

#include <metaresc.h>
#include <mr_stringify.h>
#include <mr_ic.h>
#include <mr_load.h>
#include <mr_save.h>

TYPEDEF_FUNC (mr_status_t, xdr_handler_t, (XDR *, mr_idx_t, mr_ra_ptrdes_t *));

static xdr_handler_t xdr_load_handler[];
static xdr_handler_t xdr_save_handler[];

/**
 * Loads int32_t from binary XDR stream.
 * @param xdrs XDR stream descriptor
 * @param lp pointer on int32_t
 * @return status of operation. 0 - failure, !0 - success.
 */
static bool_t
xdrra_getlong (XDR * xdrs, long * lp)
{
  mr_rarray_t * ra = (mr_rarray_t*)xdrs->x_private;

  if (NULL == ra)
    return (false);
  
  if (ra->MR_SIZE - xdrs->x_handy < sizeof (int32_t))
    return (false);
  
  /* the position of a value in the buffer is not necessarily aligned */
  char * base = ra->data.ptr;
  uint32_t value;
  memcpy (&value, &base[xdrs->x_handy], sizeof (value));
  *(int32_t*)lp = (int32_t) ntohl (value);
  xdrs->x_handy += sizeof (int32_t);
  return (true);
}

/**
 * Saves int32_t into binary XDR stream.
 * @param xdrs XDR stream descriptor
 * @param lp pointer on int32_t
 * @return status of operation. 0 - failure, !0 - success.
 */
static bool_t
xdrra_putlong (XDR * xdrs, const long * lp)
{
  mr_rarray_t * ra = (mr_rarray_t*)xdrs->x_private;
  if (NULL == ra)
    return (false);
  /* the end of the buffer is not necessarily aligned */
  char * data = mr_rarray_append (ra, sizeof (int32_t));
  if (NULL == data)
    return (false);
  uint32_t value = htonl (*(int32_t*)lp);
  memcpy (data, &value, sizeof (value));
  xdrs->x_handy += sizeof (int32_t);
  return (true);
}

/**
 * Loads opaque bytes stream from binary XDR stream.
 * @param xdrs XDR stream descriptor
 * @param addr pointer of bytes stream
 * @param len length of byte array
 * @return status of operation. 0 - failure, !0 - success.
 */
static bool_t
xdrra_getbytes (XDR * xdrs, caddr_t addr, u_int len)
{
  mr_rarray_t * ra = (mr_rarray_t*)xdrs->x_private;

  if (NULL == ra)
    return (false);

  if (ra->MR_SIZE - xdrs->x_handy < len)
    return (false);

  char * base = ra->data.ptr;
  memcpy (addr, &base[xdrs->x_handy], len);
  xdrs->x_handy += len;
  return (true);
}

/**
 * Saves opaque bytes stream into binary XDR stream.
 * @param xdrs XDR stream descriptor
 * @param addr pointer of bytes stream
 * @param len length of byte array
 * @return status of operation. 0 - failure, !0 - success.
 */
static bool_t
xdrra_putbytes (XDR * xdrs, const char * addr, u_int len)
{
  mr_rarray_t * ra = (mr_rarray_t*)xdrs->x_private;
  char * data; /* bytes of padding may start at any position */
  if (NULL == ra)
    return (false);
  data = mr_rarray_append (ra, len);
  if (NULL == data)
    return (false);
  memcpy (data, addr, len);
  xdrs->x_handy += len;
  return (true);
}

/**
 * Gets current stream position.
 * @param xdrs XDR stream descriptor
 * @return position of cursor
 */
static u_int
xdrra_getpostn (__const XDR * xdrs)
{
  return (xdrs->x_handy);
}

/**
 * Sets stream cursor position.
 * @param xdrs XDR stream descriptor
 * @param pos position to set
 * @return status
 */
static bool_t
xdrra_setpostn (XDR * xdrs, u_int pos)
{
  xdrs->x_handy = pos;
  return (true);
}

/**
 * Returns pointer on opaque data from XDR stream.
 * @param xdrs XDR stream descriptor
 * @param len length of opaque data
 * @return pointer on buffer
 */
static int32_t *
xdrra_inline (XDR * xdrs, u_int len)
{
  mr_rarray_t * ra = (mr_rarray_t*)xdrs->x_private;

  if (NULL == ra)
    return (NULL);
  
  if (ra->MR_SIZE - xdrs->x_handy < len)
    return (NULL);

  char * base = ra->data.ptr;
  return ((int32_t*)&base[xdrs->x_handy]);
}

/**
 * Deallocates XDR reader/writer for resizeable array.
 * @param xdrs XDR stream descriptor
 */
static void
xdrra_destroy (XDR * xdrs)
{
  mr_rarray_t * ra = (mr_rarray_t*)xdrs->x_private;
  if (NULL == ra)
    return;
  if (ra->data.ptr)
    MR_FREE (ra->data.ptr);
  ra->data.ptr = NULL;
  ra->MR_SIZE = ra->alloc_size = 0;
}

#ifdef HAVE_STRUCT_XDR_OPS_X_GETINT32
/**
 * Loads int32 from XDR stream.
 * @param xdrs XDR stream descriptor
 * @param ip pointer on int32
 * @return status
 */
static bool_t
xdrra_getint32 (XDR * xdrs, int32_t * ip)
{
  return (xdrra_getlong (xdrs, (long*)ip));
}
#endif /* HAVE_STRUCT_XDR_OPS_X_GETINT32 */

#ifdef HAVE_STRUCT_XDR_OPS_X_PUTINT32
/**
 * Puts int32 into XDR stream.
 * @param xdrs XDR stream descriptor
 * @param ip pointer on int32
 * @return status
 */
static bool_t
xdrra_putint32 (XDR * xdrs, const int32_t * ip)
{
  return (xdrra_putlong (xdrs, (long*)ip));
}
#endif /* HAVE_STRUCT_XDR_OPS_X_PUTINT32 */

/**
 * Constructor for XDR reader/writer for resizeable array.
 * @param xdrs XDR stream descriptor
 * @param ra resizeable array
 * @param op XDR operation XDR_DECODE XDR_ENCODE
 */
void
mr_xdrra_create (XDR * xdrs, mr_rarray_t * ra, enum xdr_op op)
{
  static struct xdr_ops xdrra_ops =
    {
      .x_getlong = (__typeof__ (xdrra_ops.x_getlong))xdrra_getlong,
      .x_putlong = (__typeof__ (xdrra_ops.x_putlong))xdrra_putlong,
      .x_getbytes = xdrra_getbytes,
      .x_putbytes = xdrra_putbytes,
      .x_getpostn = (__typeof__ (xdrra_ops.x_getpostn))xdrra_getpostn,
      .x_setpostn = xdrra_setpostn,
      .x_inline = xdrra_inline,
      .x_destroy = xdrra_destroy,
#ifdef HAVE_STRUCT_XDR_OPS_X_GETINT32
      .x_getint32 = xdrra_getint32,
#endif /* HAVE_STRUCT_XDR_OPS_X_GETINT32 */
#ifdef HAVE_STRUCT_XDR_OPS_X_PUTINT32
      .x_putint32 = xdrra_putint32,
#endif /* HAVE_STRUCT_XDR_OPS_X_PUTINT32 */
    };

  xdrs->x_op = op;
  xdrs->x_ops = &xdrra_ops;
  xdrs->x_private = (caddr_t)ra;
  xdrs->x_handy = 0;
}

/**
 * Name of the value of a node for error messages. A value without a name and
 * a type name, like an element of a pointer, is named after its parent.
 * @param ptrs array with node descriptors
 * @param idx index of the node
 * @return name of a field or of a type, an empty string if there is none
 */
static char *
xdr_node_name (mr_ra_ptrdes_t * ptrs, mr_idx_t idx)
{
  do
    {
      mr_fd_t * fdp = ptrs->ra[idx].fdp;
      if (fdp && fdp->name.str && fdp->name.str[0])
        return (fdp->name.str);
      if (fdp && fdp->stype.type && fdp->stype.type[0])
        return (fdp->stype.type);
      idx = ptrs->ra[idx].parent;
    }
  while (MR_NULL_IDX != idx);
  return ("");
}

/**
 * Checks if a failure of a stream was reported by the stream itself. A stream
 * of a resizeable array fails to write only if it is out of memory, which is
 * reported by the append to the array.
 * @param xdrs XDR stream
 * @return true if there is nothing to report
 */
static bool
xdr_failure_is_reported (XDR * xdrs)
{
  return ((XDR_ENCODE == xdrs->x_op) && (xdrra_putbytes == xdrs->x_ops->x_putbytes) && (NULL != xdrs->x_private));
}

/*
  Reports a failure to read or write a part of the value of a node and
  evaluates to MR_FAILURE.
*/
#define XDR_STREAM_FAILURE(XDRS, PTRS, IDX, WHAT) ({			\
      XDR * _xdrs_ = (XDRS);						\
      if (!xdr_failure_is_reported (_xdrs_))				\
        MR_MESSAGE (MR_LL_ERROR,					\
                    (XDR_DECODE == _xdrs_->x_op) ?			\
                    MR_MESSAGE_XDR_READ_FAILED : MR_MESSAGE_XDR_WRITE_FAILED, \
                    WHAT, xdr_node_name (PTRS, IDX));			\
      MR_FAILURE;							\
    })

/**
 * Set cross refernces within loaded data.
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static mr_status_t
mr_set_crossrefs (mr_ra_ptrdes_t * ptrs)
{
  mr_idx_t i, count = ptrs->size / sizeof (ptrs->ra[0]);
  mr_status_t status = MR_SUCCESS;

  /* in XDR a reference holds the index of the target node */
  for (i = 1; (MR_SUCCESS == status) && (i < count); ++i)
    if (ptrs->ra[i].flags & (MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE))
      if (MR_SUCCESS != mr_set_crossref (ptrs, i, ptrs->ra[i].first_child))
        status = MR_FAILURE;
  return (status);
}

/**
 * Adds a node for a value, links it to its parent and loads the value with
 * the XDR handler of its type.
 * @param data pointer on the value
 * @param fdp field descriptor of the value
 * @param xdrs XDR stream
 * @param ptrs array with descriptors of loaded data
 * @param parent index of the parent node
 * @return status
 */
static mr_status_t
xdr_load_inner (void * data, mr_fd_t * fdp, XDR * xdrs, mr_ra_ptrdes_t * ptrs, mr_idx_t parent)
{
  mr_status_t status = MR_FAILURE;
  mr_idx_t idx = mr_add_ptr_to_list (ptrs);
  if (MR_NULL_IDX == idx)
    return (MR_FAILURE);
  
  ptrs->ra[idx].data.ptr = data;

  ptrs->ra[idx].fdp = fdp;
  ptrs->ra[idx].MR_SIZE = fdp->stype.size;
  ptrs->ra[idx].mr_type = fdp->stype.mr_type;
  ptrs->ra[idx].mr_type_aux = fdp->stype.mr_type_aux;

  mr_add_child (ptrs, parent, idx);

  xdr_handler_t load_handler = NULL;
  if ((fdp->stype.mr_type >= 0) && (fdp->stype.mr_type < MR_TYPE_LAST))
    load_handler = xdr_load_handler[fdp->stype.mr_type];
  
  if (load_handler)
    status = load_handler (xdrs, idx, ptrs);
  else
    MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNSUPPORTED_NODE_TYPE, fdp->stype.mr_type);

  /* non persistent descriptors are local variables of the callers, so they can't be referenced after return */
  if (fdp->non_persistent)
    ptrs->ra[idx].fdp = fdp->stype.tdp ? &fdp->stype.tdp->mr_ptr_fd : NULL;

  return (status);
}

/**
 * Loads a value from an XDR stream, resolves references and validates the
 * loaded data. A failed load frees everything it allocated.
 * @param data pointer on the value to load into
 * @param fdp field descriptor of the value
 * @param xdrs XDR stream
 * @return status
 */
mr_status_t
mr_xdr_load (void * data, mr_fd_t * fdp, XDR * xdrs)
{
  if (NULL == data)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_NULL_POINTER);
      return (MR_FAILURE);
    }

  mr_ra_ptrdes_t ptrs = { .ra = NULL, .size = 0, .alloc_size = 0, };
  mr_add_ptr_to_list (&ptrs);
  if (NULL == ptrs.ra)
    return (MR_FAILURE);

  mr_status_t status = xdr_load_inner (data, fdp, xdrs, &ptrs, 0);

  if (MR_SUCCESS == status)
    status = mr_set_crossrefs (&ptrs);

  if (MR_SUCCESS == status)
    status = mr_validate_load (&ptrs);

  /* a failed load must not leave allocated memory behind */
  if (MR_SUCCESS != status)
    mr_free_loaded_pointers (&ptrs);

  if (ptrs.ra != NULL)
    MR_FREE (ptrs.ra);
  return (status);
}

/**
 * Handler for MR_TYPE_NONE.
 * @param xdrs XDR stream descriptor
 * @param idx index of node in ptrs
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static mr_status_t
xdr_none (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  return (MR_SUCCESS);
}

/**
 * Handler for type char.
 * @param xdrs XDR stream descriptor
 * @param cp pointer on char
 * @return status
 */
bool_t
xdr_int8_t (XDR * xdrs, int8_t * cp)
{
  int x = 0;
  if (XDR_ENCODE == xdrs->x_op)
    x = *cp;
  if (!xdr_int (xdrs, &x))
    return (false);
  if (XDR_DECODE == xdrs->x_op)
    *cp = x;
  return (true);
}

/**
 * Encodes or decodes an unsigned byte. Not provided by all XDR libraries.
 * @param xdrs XDR stream
 * @param cp pointer on the value
 * @return true on success
 */
bool_t
xdr_uint8_t (XDR * xdrs, uint8_t * cp)
{
  return (xdr_int8_t (xdrs, (int8_t*)cp));
}

/**
 * Encodes or decodes a 64 bit integer as two 32 bit words, high word first.
 * @param xdrs XDR stream
 * @param int64 pointer on the value
 * @return true on success
 */
bool_t
xdr_int64_t (XDR * xdrs, int64_t * int64)
{
  int32_t hi, low;

  switch (xdrs->x_op)
    {
    case XDR_ENCODE:
      hi = *int64 >> 32;
      low = *int64;
      if (!XDR_PUTINT32 (xdrs, &hi))
        return (false);
      return (XDR_PUTINT32 (xdrs, &low));

    case XDR_DECODE:
      if (!XDR_GETINT32 (xdrs, &hi))
        return (false);
      if (!XDR_GETINT32 (xdrs, &low))
        return (false);
      *int64 = ((uint64_t) hi) << 32 | (uint32_t) low;
      return (true);

    case XDR_FREE:
      return (true);

    default:
      return (false);
    }
}

/**
 * Encodes or decodes an unsigned 64 bit integer.
 * @param xdrs XDR stream
 * @param uint64 pointer on the value
 * @return true on success
 */
bool_t
xdr_uint64_t (XDR * xdrs, uint64_t * uint64)
{
  return (xdr_int64_t (xdrs, (int64_t*) uint64));
}

/*
  Defines static mr_status_t _xdr_<TYPE> (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs),
  an XDR handler that encodes or decodes the integer node idx with xdr_<TYPE>.
  It returns MR_SUCCESS or MR_FAILURE.
*/
#define XDR_INT_TYPE(TYPE)						\
  static mr_status_t _xdr_ ## TYPE (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs) \
  {									\
    return (xdr_ ## TYPE (xdrs, ptrs->ra[idx].data.ptr) ?		\
            MR_SUCCESS : XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the value")); \
  }

XDR_INT_TYPE (uint8_t)
XDR_INT_TYPE (int8_t)
XDR_INT_TYPE (uint16_t)
XDR_INT_TYPE (int16_t)
XDR_INT_TYPE (uint32_t)
XDR_INT_TYPE (int32_t)
XDR_INT_TYPE (uint64_t)
XDR_INT_TYPE (int64_t)

/**
 * XDR handler for a 128 bit integer, encoded as two 64 bit words.
 * @param xdrs XDR stream
 * @param idx index of the node
 * @param ptrs array with node descriptors
 * @return status
 */
static mr_status_t _xdr_uint128_t (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  uint64_t * u64 = ptrs->ra[idx].data.ptr;
  if (!xdr_uint64_t (xdrs, &u64[0]) || !xdr_uint64_t (xdrs, &u64[1]))
    return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the value"));
  return (MR_SUCCESS);
}

/**
 * Handler for type float.
 * @param xdrs XDR stream descriptor
 * @param idx index of node in ptrs
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static mr_status_t
xdr_float_ (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  return (xdr_float (xdrs, ptrs->ra[idx].data.ptr) ?
          MR_SUCCESS : XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the value"));
}

/*
  Defines static mr_status_t xdr_complex_<NAME_SUFFIX> (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs),
  an XDR handler that encodes or decodes a complex TYPE_NAME node as its real and imaginary parts.
  It returns MR_SUCCESS or MR_FAILURE.
*/
#define XDR_COMPLEX(NAME_SUFFIX, TYPE_NAME)				\
  static mr_status_t xdr_complex_ ## NAME_SUFFIX (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs) { \
    TYPE_NAME real = 0;							\
    TYPE_NAME imag = 0;							\
    complex TYPE_NAME x = 0;						\
    if (XDR_ENCODE == xdrs->x_op)					\
      {									\
        x = *(complex TYPE_NAME*)ptrs->ra[idx].data.ptr;                \
        real = __real__ x;						\
        imag = __imag__ x;						\
      }									\
    if (!xdr_ ## NAME_SUFFIX (xdrs, &real) || !xdr_ ## NAME_SUFFIX (xdrs, &imag)) \
      return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the value"));	\
    if (XDR_DECODE == xdrs->x_op)					\
      {									\
        __real__ x = real;						\
        __imag__ x = imag;						\
        *(complex TYPE_NAME*)ptrs->ra[idx].data.ptr = x;                \
      }									\
    return (MR_SUCCESS);                                                \
  }

XDR_COMPLEX (float, float);

/**
 * Handler for type double.
 * @param xdrs XDR stream descriptor
 * @param idx index of node in ptrs
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static mr_status_t
xdr_double_ (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  return (xdr_double (xdrs, ptrs->ra[idx].data.ptr) ?
          MR_SUCCESS : XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the value"));
}

XDR_COMPLEX (double, double);

/**
 * Handler for type long double. Saves as opaque data binary representation of long double in memeory. Assumes that CPU uses ieee854 standard.
 * @param xdrs XDR stream descriptor
 * @param idx index of node in ptrs
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static bool_t
xdr_long_double (XDR * xdrs, long double * data)
{
  return (xdr_opaque (xdrs, (void*)data, MR_SIZEOF_LONG_DOUBLE));
}

/**
 * XDR handler for a long double node.
 * @param xdrs XDR stream
 * @param idx index of the node
 * @param ptrs array with node descriptors
 * @return status
 */
static mr_status_t
xdr_long_double_ (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  return (xdr_long_double (xdrs, ptrs->ra[idx].data.ptr) ?
          MR_SUCCESS : XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the value"));
}

XDR_COMPLEX (long_double, long double);

/*
  The size of a memory page. Opaque data is appended to a block in chunks that
  start from it and double.
*/
#define XDR_LOAD_CHUNK (1 << 12)

/* xdr_opaque skips padding after every chunk of opaque data, only the last one may have it */
_Static_assert (0 == XDR_LOAD_CHUNK % BYTES_PER_XDR_UNIT,
                "XDR_LOAD_CHUNK must be a multiple of BYTES_PER_XDR_UNIT");

/**
 * Appends to a block that grows with the data that is read. The last append
 * leaves the block with the exact size of the data, without unused memory.
 * @param ra resizeable array of the block
 * @param size number of bytes to append
 * @param last true if nothing is appended after it
 * @return pointer on the appended bytes or NULL if out of memory, the block of
 * the array is still valid then
 */
static char *
xdr_append (mr_rarray_t * ra, size_t size, bool last)
{
  size_t total = ra->MR_SIZE + size;
  /* the append does not reallocate a block of the exact size */
  if (last && (total > 0) && (total != (size_t)ra->alloc_size))
    {
      void * block = MR_REALLOC (ra->data.ptr, total);
      if (NULL == block)
        {
          MR_MESSAGE (MR_LL_FATAL, MR_MESSAGE_OUT_OF_MEMORY);
          return (NULL);
        }
      ra->data.ptr = block;
      ra->alloc_size = total;
    }
  return (mr_rarray_append (ra, size));
}

/**
 * Loads opaque data from a stream into a block that grows with the data that
 * is read. A size from a hostile stream allocates memory in proportion to the
 * data that the stream has.
 * @param xdrs XDR stream
 * @param block pointer on the block, NULL or allocated, receives the grown
 * block; on failure it is still a valid block (or NULL) for the rollback
 * @param capacity number of bytes allocated in the block
 * @param size number of bytes of the data in the stream
 * @param extra zero bytes allocated after the data (a terminating zero)
 * @param ptrs array with node descriptors
 * @param idx index of the node of the data
 * @return status
 */
static mr_status_t
xdr_load_opaque (XDR * xdrs, char ** block, size_t capacity, uint32_t size, size_t extra, mr_ra_ptrdes_t * ptrs, mr_idx_t idx)
{
  size_t loaded = 0;
  size_t chunk = XDR_LOAD_CHUNK;
  mr_rarray_t ra = { .data.ptr = *block, .alloc_size = capacity, .type = "char", };

  for (;;)
    {
      size_t data_size = MR_MIN ((size_t)size - loaded, chunk);
      bool last = (loaded + data_size == size);
      size_t tail_size = data_size + (last ? extra : 0);
      char * tail = xdr_append (&ra, tail_size, last);
      if (NULL == tail)
        return (MR_FAILURE);
      *block = ra.data.ptr;

      /* also skips the padding of the data, which follows the last chunk */
      if (!xdr_opaque (xdrs, tail, data_size))
        {
          memset (tail, 0, tail_size);
          return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the data"));
        }
      memset (&tail[data_size], 0, tail_size - data_size);

      loaded += data_size;
      if (loaded == size)
        break;
      chunk *= 2;
    }

  return (MR_SUCCESS);
}

/**
 * Handler for char arrays.
 * @param xdrs XDR stream descriptor
 * @param idx index of node in ptrs
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static mr_status_t
xdr_char_array_ (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  mr_idx_t parent = ptrs->ra[idx].parent;
  mr_ptrdes_t * ptrdes = &ptrs->ra[idx];
  /*
    A pointer on a char array type without a descriptor has elements of unknown size.
    xdr_load_pointer allocates a single byte for it, and the string grows to the length
    from the stream. Elements of a known size are fixed char arrays in the block of the pointer.
  */
  bool is_a_dynamic_string = ((parent != MR_NULL_IDX) && (MR_TYPE_POINTER == ptrs->ra[parent].mr_type)
                              && ((NULL == ptrdes->fdp) || (0 == ptrdes->fdp->stype.size)));
  uint32_t str_len;

  if (XDR_ENCODE == xdrs->x_op)
    {
      /* save sets MR_SIZE of a char array to its size, also for the elements of pointers */
      typeof (ptrdes->MR_SIZE) size = ptrdes->MR_SIZE;
      char * string = ptrs->ra[idx].data.string;
      for (str_len = 0; (str_len < size) && (*string != 0); ++str_len)
        ++string;

      if (str_len < size)
        str_len += 1;
    }

  if (!xdr_uint32_t (xdrs, &str_len))
    return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the length"));

  if (XDR_DECODE == xdrs->x_op)
    {
      if (is_a_dynamic_string)
        {
          /* dynamic string: xdr_load_pointer allocated a single byte, the block grows with the data */
          char * data = ptrs->ra[idx].data.ptr;
          mr_status_t status = xdr_load_opaque (xdrs, &data, sizeof (char), str_len, 0, ptrs, idx);
          /* also on failure: the rollback frees the block through the pointer */
          *(void**)ptrs->ra[parent].data.ptr = ptrs->ra[idx].data.ptr = data;
          return (status);
        }
      else
        {
          /* fixed-size char array: a length from the stream that exceeds the
             declared field size would overflow the inline buffer */
          uint32_t max_size = ptrdes->fdp ? ptrdes->fdp->stype.size : 0;
          if (str_len > max_size)
            {
              MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_RANGE_CHECK, xdr_node_name (ptrs, idx));
              return (MR_FAILURE);
            }
        }
    }
  return (xdr_opaque (xdrs, ptrs->ra[idx].data.ptr, str_len) ?
          MR_SUCCESS : XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the characters"));
}

/* flags that XDR save writes for pointers and strings, MR_IS_TYPED is set only by the CINIT loader */
#define XDR_PTRDES_FLAGS (MR_IS_NULL | MR_IS_REFERENCE | MR_IS_REFERENCED | MR_IS_CONTENT_REFERENCE | MR_IS_UNNAMED)

/**
 * Loads flags of a pointer or a string node from XDR stream and rejects
 * values that XDR save never writes.
 * @param xdrs XDR stream descriptor
 * @param idx index of node in ptrs
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static mr_status_t
xdr_load_flags (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  uint8_t flags = 0;
  if (!xdr_uint8_t (xdrs, &flags))
    return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the flags"));

  /* unknown bits, or a node that is both a reference and a content reference */
  if ((flags & ~XDR_PTRDES_FLAGS) ||
      ((flags & MR_IS_REFERENCE) && (flags & MR_IS_CONTENT_REFERENCE)))
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_XDR_WRONG_FLAGS, flags);
      return (MR_FAILURE);
    }

  ptrs->ra[idx].flags = flags;
  return (MR_SUCCESS);
}

/**
 * Save handler for char pointers.
 * @param xdrs XDR stream descriptor
 * @param idx index of node in ptrs
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static mr_status_t
xdr_save_string (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  if (!xdr_uint8_t (xdrs, (uint8_t*)&ptrs->ra[idx].flags))
    return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the flags"));

  if (ptrs->ra[idx].flags & (MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE))
    {
      uint32_t ref_idx = ptrs->ra[ptrs->ra[idx].first_child].idx;
      if (!xdr_uint32_t (xdrs, &ref_idx))
        return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the reference index"));
    }
  else if (!(ptrs->ra[idx].flags & MR_IS_NULL))
    {
      void ** str = ptrs->ra[idx].data.ptr;
      uint32_t size = strlen (*str);

      if (!xdr_uint32_t (xdrs, &size))
        return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the length"));
      if (!xdr_opaque (xdrs, *str, size))
        return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the characters"));
    }
  return (MR_SUCCESS);
}

/**
 * Load handler for char pointers.
 * @param xdrs XDR stream descriptor
 * @param idx index of node in ptrs
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static mr_status_t
xdr_load_string (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  /* the pointer must be initialized before any failure, otherwise rollback would free garbage */
  *(char**)ptrs->ra[idx].data.ptr = NULL;

  if (MR_SUCCESS != xdr_load_flags (xdrs, idx, ptrs))
    return (MR_FAILURE);

  if (ptrs->ra[idx].flags & (MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE))
    {
      uint32_t ref_idx = MR_NULL_IDX;
      if (!xdr_uint32_t (xdrs, &ref_idx))
        return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the reference index"));
      ptrs->ra[idx].first_child = ref_idx;
      return (MR_SUCCESS);
    }
  else if (ptrs->ra[idx].flags & MR_IS_NULL)
    {
      char ** str = ptrs->ra[idx].data.ptr;
      *str = NULL;
      return (MR_SUCCESS);
    }
  else
    {
      char ** str = ptrs->ra[idx].data.ptr;
      uint32_t size = 0;
      *str = NULL;
      if (!xdr_uint32_t (xdrs, &size))
        return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the length"));
      /* the size of the block with a terminating zero must not wrap around */
      if (UINT32_MAX == size)
        {
          MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_RANGE_CHECK, xdr_node_name (ptrs, idx));
          return (MR_FAILURE);
        }
      return (xdr_load_opaque (xdrs, str, 0, size, sizeof (char), ptrs, idx));
    }
}

/**
 * Load handler for structures.
 * @param xdrs XDR stream descriptor
 * @param idx index of node in ptrs
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static mr_status_t
xdr_load_struct (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  mr_td_t * tdp = ptrs->ra[idx].fdp ? ptrs->ra[idx].fdp->stype.tdp : NULL;
  char * data = ptrs->ra[idx].data.ptr;

  if (NULL == tdp)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_NO_TYPE_DESCRIPTOR, xdr_node_name (ptrs, idx));
      return (MR_FAILURE);
    }

  mr_idx_t i;
  for (i = 0; i < tdp->param.struct_param.fields_count; ++i)
    {
      mr_fd_t * fdp = tdp->param.struct_param.fields[i];
      if (MR_SUCCESS != xdr_load_inner (&data[fdp->offset], fdp, xdrs, ptrs, idx))
        return (MR_FAILURE);
    }
  return (MR_SUCCESS);
}

/*
  Union mr_ptr_t might be different on source and destination computer. That's why union branch could be identified only by name, not index.
*/
/**
 * Save handler for unions. Saves discriminator as a string.
 * @param xdrs XDR stream descriptor
 * @param idx index of node in ptrs
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static mr_status_t
xdr_save_union (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  /* save union branch field name as string */
  char * dummy_str = "";
  mr_ptrdes_t ptrdes = { /* temporary pointer descriptor for this string */
    .fdp = ptrs->ra[idx].fdp,
    .data.ptr = &dummy_str,
    .flags = MR_NO_FLAGS,
  };

  if (ptrs->ra[idx].first_child != MR_NULL_IDX)
    {
      mr_idx_t first_child = ptrs->ra[idx].first_child;
      if (ptrs->ra[first_child].fdp)
        ptrdes.data.ptr = &ptrs->ra[first_child].fdp->name.str;
    }
  mr_ra_ptrdes_t ptrs_ = { .ra = &ptrdes, .size = sizeof (ptrdes), .alloc_size = -1, }; /* temporary resizeable array */
  return (xdr_save_string (xdrs, 0, &ptrs_));
}

/**
 * Load handler for unions.
 * @param xdrs XDR stream descriptor
 * @param idx index of node in ptrs
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static mr_status_t
xdr_load_union (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  mr_td_t * tdp = ptrs->ra[idx].fdp ? ptrs->ra[idx].fdp->stype.tdp : NULL;
  char * data = ptrs->ra[idx].data.ptr;
  mr_ptrdes_t ptrdes = { .fdp = ptrs->ra[idx].fdp, }; /* temporary pointer descriptor for the flags of union discriminator string */
  mr_ra_ptrdes_t ptrs_ = { .ra = &ptrdes, .size = sizeof (ptrdes), .alloc_size = -1, }; /* temporary resizeable array */
  uint32_t length = 0;

  if (NULL == tdp)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_NO_TYPE_DESCRIPTOR, xdr_node_name (ptrs, idx));
      return (MR_FAILURE);
    }

  if (MR_SUCCESS != xdr_load_flags (xdrs, 0, &ptrs_))
    return (MR_FAILURE);

  /* a NULL string or a reference is not a name of a branch */
  if (ptrdes.flags & (MR_IS_NULL | MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE))
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_XDR_WRONG_FLAGS, ptrdes.flags);
      return (MR_FAILURE);
    }

  if (!xdr_uint32_t (xdrs, &length))
    return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the length of the branch name"));

  /* the name is loaded to a buffer on the stack, a longer one can't be a name of a branch */
  size_t max_length = tdp->param.struct_param.field_name_max_length;
  size_t name_length = MR_MIN (length, max_length);
  char name[max_length + 1];
  if (!xdr_opaque (xdrs, name, name_length))
    return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the branch name"));
  name[name_length] = 0;

  if (name_length != length) /* too long name, the message shows a prefix of it */
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNION_DISCRIMINATOR_ERROR, name);
      return (MR_FAILURE);
    }

  if (0 == tdp->param.struct_param.fields_count) /* check for an empty union */
    return (MR_SUCCESS);

  mr_fd_t * fdp = mr_get_fd_by_name (tdp, name);
  if (NULL == fdp)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNION_DISCRIMINATOR_ERROR, name);
      return (MR_FAILURE);
    }
  return (xdr_load_inner (data + fdp->offset, fdp, xdrs, ptrs, idx));
}

/**
 * Saves enum value as a string.
 * @param xdrs XDR stream descriptor
 * @param idx index of node in ptrs
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static mr_status_t
_xdr_enum (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  mr_td_t * tdp = ptrs->ra[idx].fdp ? ptrs->ra[idx].fdp->stype.tdp : NULL;

  if (NULL == tdp)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_NO_TYPE_DESCRIPTOR, xdr_node_name (ptrs, idx));
      return (MR_FAILURE);
    }

  switch (tdp->param.enum_param.mr_type_effective)
    {
    case MR_TYPE_UINT8: return (_xdr_uint8_t (xdrs, idx, ptrs));
    case MR_TYPE_INT8: return (_xdr_int8_t (xdrs, idx, ptrs));
    case MR_TYPE_UINT16: return (_xdr_uint16_t (xdrs, idx, ptrs));
    case MR_TYPE_INT16: return (_xdr_int16_t (xdrs, idx, ptrs));
    case MR_TYPE_UINT32: return (_xdr_uint32_t (xdrs, idx, ptrs));
    case MR_TYPE_INT32: return (_xdr_int32_t (xdrs, idx, ptrs));
    case MR_TYPE_UINT64: return (_xdr_uint64_t (xdrs, idx, ptrs));
    case MR_TYPE_INT64: return (_xdr_int64_t (xdrs, idx, ptrs));
    default: break;
    }
  MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_BAD_ENUM_TYPE, tdp->param.enum_param.mr_type_effective);
  return (MR_FAILURE);
}

/**
 * Encodes or decodes the value of a pointer as an unsigned integer of the
 * pointer size.
 * @param xdrs XDR stream
 * @param idx index of the node
 * @param ptrs array with node descriptors
 * @return status
 */
static mr_status_t
mr_xdr_pointer (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  switch (sizeof (void *))
    {
    case sizeof (uint8_t): return (_xdr_uint8_t (xdrs, idx, ptrs));
    case sizeof (uint16_t): return (_xdr_uint16_t (xdrs, idx, ptrs));
    case sizeof (uint32_t): return (_xdr_uint32_t (xdrs, idx, ptrs));
    case sizeof (uint64_t): return (_xdr_uint64_t (xdrs, idx, ptrs));
    case sizeof (mr_uint128_t): return (_xdr_uint128_t (xdrs, idx, ptrs));
    }
  MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNSUPPORTED_NODE_TYPE, ptrs->ra[idx].mr_type);
  return (MR_FAILURE);
}

/**
 * XDR handler for a bool node, encoded as an unsigned integer of the size of
 * bool.
 * @param xdrs XDR stream
 * @param idx index of the node
 * @param ptrs array with node descriptors
 * @return status
 */
static mr_status_t
mr_xdr_bool (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  switch (sizeof (bool))
    {
    case sizeof (uint8_t): return (_xdr_uint8_t (xdrs, idx, ptrs));
    case sizeof (uint16_t): return (_xdr_uint16_t (xdrs, idx, ptrs));
    case sizeof (uint32_t): return (_xdr_uint32_t (xdrs, idx, ptrs));
    case sizeof (uint64_t): return (_xdr_uint64_t (xdrs, idx, ptrs));
    case sizeof (mr_uint128_t): return (_xdr_uint128_t (xdrs, idx, ptrs));
    }
  MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNSUPPORTED_NODE_TYPE, ptrs->ra[idx].mr_type);
  return (MR_FAILURE);
}

/**
 * Saves/loads bit field value according its type.
 * @param xdrs XDR stream descriptor
 * @param fdp field descriptor
 * @param data pointer on data
 * @return status
 */
static mr_status_t
xdr_bitfield_value (XDR * xdrs, mr_fd_t * fdp, void * data)
{
  mr_ptrdes_t ptrdes = { .fdp = fdp, .data.ptr = data, };
  mr_ra_ptrdes_t ptrs = { .ra = &ptrdes, .size = sizeof (ptrdes), .alloc_size = -1, };
  
  if (XDR_ENCODE == xdrs->x_op)
    return (xdr_save_handler[fdp->stype.mr_type_aux] (xdrs, 0, &ptrs));
  else if (XDR_DECODE == xdrs->x_op)
    return (xdr_load_handler[fdp->stype.mr_type_aux] (xdrs, 0, &ptrs));
  else
    return (MR_SUCCESS);
}

/**
 * Saves bit field into XDR stream.
 * @param xdrs XDR stream descriptor
 * @param idx index of node in ptrs
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static mr_status_t
xdr_save_bitfield (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  mr_uintmax_t value;
  if (MR_SUCCESS != mr_save_bitfield_value (&ptrs->ra[idx], &value))
    return (MR_FAILURE);
  return (xdr_bitfield_value (xdrs, ptrs->ra[idx].fdp, &value));
}

/**
 * Loads bit field from XDR stream.
 * @param xdrs XDR stream descriptor
 * @param idx index of node in ptrs
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static mr_status_t
xdr_load_bitfield (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  mr_uintmax_t value;
  if (MR_SUCCESS != xdr_bitfield_value (xdrs, ptrs->ra[idx].fdp, &value))
    return (MR_FAILURE);
  return (mr_load_bitfield_value (&ptrs->ra[idx], &value));
}

/**
 * Saves the number of loaded bytes of a single dimension array field. Other
 * arrays have a fixed size and save nothing.
 * @param xdrs XDR stream
 * @param idx index of the array node
 * @param ptrs array with node descriptors
 * @return status
 */
static mr_status_t
xdr_save_array (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  /* only for single dimensional arrays store actual size */
  if (!ptrs->ra[idx].fdp->non_persistent)
    if ((ptrs->ra[idx].fdp->stype.dim.dim_count == 1) &&
        (ptrs->ra[idx].fdp->stype.dim.dim[0] != 0))
      if (!xdr_uint32_t (xdrs, &ptrs->ra[idx].MR_SIZE))
        return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the size"));
  return (MR_SUCCESS);
}

/**
 * Loads an array from XDR stream. A single dimensional array of a structure
 * is preceded by the number of bytes of its loaded elements.
 * @param xdrs XDR stream descriptor
 * @param idx index of node in ptrs
 * @param ptrs array with descriptor of loaded data
 * @return status
 */
static mr_status_t
xdr_load_array (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  char * data = ptrs->ra[idx].data.ptr;
  mr_fd_t fd_ = *ptrs->ra[idx].fdp;
  mr_idx_t i, count = fd_.stype.dim.dim[0];
  mr_idx_t max_count = count; /* declared capacity of the inline array */

  if (0 == count)
    return (MR_SUCCESS);

  fd_.non_persistent = true;
  fd_.stype.size /= count;

  if (fd_.stype.dim.dim_count == 1)
    {
      fd_.stype.mr_type = fd_.stype.mr_type_aux;
      fd_.stype.mr_type_aux = fd_.stype.tdp ? fd_.stype.tdp->mr_type : MR_TYPE_VOID;

      if (!ptrs->ra[idx].fdp->non_persistent)
        {
          /* only for single dimensional array dynamic sizing is supported */
          if (!xdr_uint32_t (xdrs, &ptrs->ra[idx].MR_SIZE))
            return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the size"));

          if (fd_.stype.size == 0)
            return (MR_SUCCESS);

          if (ptrs->ra[idx].MR_SIZE % fd_.stype.size != 0)
            {
              MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_WRONG_ARRAY_SIZE, ptrs->ra[idx].MR_SIZE);
              return (MR_FAILURE);
            }

          count = ptrs->ra[idx].MR_SIZE / fd_.stype.size;
          /* a count from the stream larger than the declared array capacity
             would write past the inline buffer */
          if (count > max_count)
            {
              MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_RANGE_CHECK, fd_.name.str);
              return (MR_FAILURE);
            }
          ptrs->ra[idx].MR_SIZE = count * fd_.stype.size;
        }
    }
  else
    {
      --fd_.stype.dim.dim_count;
      memmove (&fd_.stype.dim.dim[0], &fd_.stype.dim.dim[1], fd_.stype.dim.dim_count * sizeof (fd_.stype.dim.dim[0]));
    }

  for (i = 0; i < count; ++i)
    if (MR_SUCCESS != xdr_load_inner (&data[i * fd_.stype.size], &fd_, xdrs, ptrs, idx))
      return (MR_FAILURE);

  return (MR_SUCCESS);
}

/**
 * XDR serializes a field void * MR_OPAQUE_DATA as a single block of bytes,
 * with the size from its size field. Save has no nodes for the content of
 * void pointers and marks them as NULL, the other formats save it as NULL.
 * Pointers on other types in a field MR_OPAQUE_DATA are saved as usual.
 * @param ptrdes descriptor of a pointer node
 * @return true if the node is a field void * MR_OPAQUE_DATA
 */
static bool
xdr_is_opaque_data (mr_ptrdes_t * ptrdes)
{
  static mr_hashed_string_t opaque_data = { .str = MR_OPAQUE_DATA_STR, };
  mr_fd_t * fdp = ptrdes->fdp;

  if ((MR_TYPE_POINTER != ptrdes->mr_type) || (MR_TYPE_VOID != ptrdes->mr_type_aux) ||
      (NULL == fdp) || (NULL == fdp->name.str))
    return (false);
  /* names of registered fields are hashed, so most of the fields are rejected without a comparison of strings */
  if ((0 != fdp->name.hash_value) && (fdp->name.hash_value != mr_hashed_string_get_hash (&opaque_data)))
    return (false);
  return (0 == strcmp (fdp->name.str, MR_OPAQUE_DATA_STR));
}

/**
 * Saves pointer into binary XDR stream. First go the flags of the node.
 * A reference is followed by the index of the target node. A pointer that
 * is not NULL is followed by the size of its block in bytes, and opaque
 * data by the bytes of the block. Elements of other pointers are saved
 * as child nodes.
 * @param xdrs XDR stream descriptor
 * @param idx index of the node in nodes collection
 * @param ptrs resizeable array with pointers descriptors
 * @return MR_SUCCESS or MR_FAILURE
 */
static mr_status_t
xdr_save_pointer (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  mr_ptrdes_t * ptrdes = &ptrs->ra[idx];
  void * block = *(void**)ptrdes->data.ptr;
  /*
    save marks void pointers as NULL, because they have no nodes for the content,
    but the block of opaque data is written as is with the size from its size field
  */
  bool opaque = !(ptrdes->flags & (MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE)) &&
    (NULL != block) && (ptrdes->MR_SIZE > 0) && xdr_is_opaque_data (ptrdes);
  uint8_t flags = ptrdes->flags;

  if (opaque)
    flags &= ~MR_IS_NULL;

  if (!xdr_uint8_t (xdrs, &flags))
    return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the flags"));

  if (flags & (MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE))
    {
      uint32_t ref_idx = ptrs->ra[ptrdes->first_child].idx;
      return (xdr_uint32_t (xdrs, &ref_idx) ?
              MR_SUCCESS : XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the reference index"));
    }

  if (flags & MR_IS_NULL)
    return (MR_SUCCESS);

  if (!xdr_uint32_t (xdrs, &ptrdes->MR_SIZE))
    return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the size"));

  if (opaque && !xdr_opaque (xdrs, block, ptrdes->MR_SIZE))
    return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the data"));

  return (MR_SUCCESS);
}

/**
 * Updates nodes of the elements of a pointer that were loaded into an old block
 * of the elements. A node of an element, or of its field, points into the block
 * that was current while the element was loaded. Every element is checked, as a
 * block may return to an address that it has had before. The nodes of a moved
 * element are the node of the element and the nodes of everything inside of it.
 * The elements of a nested pointer are stored in a block of their own, so the
 * walk does not descend into them, and every node is moved only with its block.
 * @param ptrs resizeable array with pointers descriptors
 * @param idx index of the node of the pointer, the elements are its children
 * @param block the final block of the elements
 * @param size size of an element
 */
static void
xdr_move_elements (mr_ra_ptrdes_t * ptrs, mr_idx_t idx, uintptr_t block, size_t size)
{
  mr_idx_t element;

  for (element = ptrs->ra[idx].first_child; element != MR_NULL_IDX; element = ptrs->ra[element].next)
    {
      /* integers: the old blocks are freed */
      uintptr_t shift = block - ptrs->ra[element].data.uintptr;
      block += size;
      if (0 == shift)
        continue;

      mr_idx_t node = element;
      for (;;)
        {
          mr_ptrdes_t * ptrdes = &ptrs->ra[node];
          ptrdes->data.uintptr += shift;

          /* only pointers and strings can be references, their first child is the index of the target */
          if ((MR_TYPE_POINTER != ptrdes->mr_type) && (MR_TYPE_STRING != ptrdes->mr_type) &&
              (MR_NULL_IDX != ptrdes->first_child))
            node = ptrdes->first_child;
          else
            {
              while ((node != element) && (MR_NULL_IDX == ptrs->ra[node].next))
                node = ptrs->ra[node].parent;
              if (node == element)
                break;
              node = ptrs->ra[node].next;
            }
        }
    }
}

/**
 * Loads pointer from binary XDR stream.
 * @param xdrs XDR stream descriptor
 * @param idx index of the node in nodes collection
 * @param ptrs resizeable array with pointers descriptors
 * @return status of operation
 */
static mr_status_t
xdr_load_pointer (XDR * xdrs, mr_idx_t idx, mr_ra_ptrdes_t * ptrs)
{
  char ** data = ptrs->ra[idx].data.ptr;
  mr_td_t * tdp = ptrs->ra[idx].fdp ? ptrs->ra[idx].fdp->stype.tdp : NULL;
  mr_fd_t fd_;
  
  memset (&fd_, 0, sizeof (fd_));
  fd_.non_persistent = true;
  fd_.unnamed = true;
  fd_.stype.mr_type = ptrs->ra[idx].mr_type_aux;
  fd_.stype.mr_type_aux = tdp ? tdp->mr_type : MR_TYPE_VOID;
  fd_.stype.tdp = tdp;
  fd_.stype.size = mr_type_size (fd_.stype.mr_type);
  if (fd_.stype.size == 0)
    fd_.stype.size = fd_.stype.tdp ? fd_.stype.tdp->size : 0;
  
  *data = NULL;

  if (MR_SUCCESS != xdr_load_flags (xdrs, idx, ptrs))
    return (MR_FAILURE);

  if (ptrs->ra[idx].flags & (MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE))
    {
      uint32_t ref_idx = MR_NULL_IDX;
      if (!xdr_uint32_t (xdrs, &ref_idx))
        return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the reference index"));
      ptrs->ra[idx].first_child = ref_idx;
      return (MR_SUCCESS);
    }

  if (ptrs->ra[idx].flags & MR_IS_NULL)
    return (MR_SUCCESS);

  if (!xdr_uint32_t (xdrs, &ptrs->ra[idx].MR_SIZE))
    return (XDR_STREAM_FAILURE (xdrs, ptrs, idx, "the size"));

  /* a pointer that is not NULL has a block */
  if (ptrs->ra[idx].MR_SIZE == 0)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_WRONG_ARRAY_SIZE, ptrs->ra[idx].MR_SIZE);
      return (MR_FAILURE);
    }

  if (xdr_is_opaque_data (&ptrs->ra[idx]))
    return (xdr_load_opaque (xdrs, data, 0, ptrs->ra[idx].MR_SIZE, 0, ptrs, idx));

  mr_idx_t count = 1;
  if (fd_.stype.size == 0) /* types with zero size used for dynamics strings allocation */
    ptrs->ra[idx].MR_SIZE = sizeof (char);
  else
    {
      if (ptrs->ra[idx].MR_SIZE % fd_.stype.size != 0)
        {
          MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_WRONG_ARRAY_SIZE, ptrs->ra[idx].MR_SIZE);
          return (MR_FAILURE);
        }
      count = ptrs->ra[idx].MR_SIZE / fd_.stype.size;
    }

  /*
    The block of the elements grows with the elements that are read, so a count
    from a hostile stream does not allocate memory that the stream does not have.
  */
  /* the single element of a dynamic string has no size, its block has one byte */
  size_t size = fd_.stype.size ? fd_.stype.size : ptrs->ra[idx].MR_SIZE;
  mr_rarray_t ra = { .type = "char", };
  mr_status_t status = MR_SUCCESS;
  mr_idx_t i;
  for (i = 0; (i < count) && (MR_SUCCESS == status); ++i)
    {
      char * element = xdr_append (&ra, size, i + 1 == count);
      if (NULL == element)
        {
          status = MR_FAILURE;
          break;
        }
      /* the loader of a dynamic string replaces the block of its single element */
      *data = ra.data.ptr;

      /* elements are loaded into zeroed memory */
      memset (element, 0, size);
      status = xdr_load_inner (element, &fd_, xdrs, ptrs, idx);
    }

  /*
    Also on failure: the rollback frees memory through the nodes. The block is
    taken from the pointer, which has the block of a loaded dynamic string.
  */
  xdr_move_elements (ptrs, idx, *(uintptr_t*)data, size);

  return (status);
}

/**
 * Init save handlers Table
 */
static xdr_handler_t xdr_save_handler[MR_TYPE_LAST] =
  {
    [MR_TYPE_NONE] = xdr_none,
    [MR_TYPE_VOID] = xdr_none,
    [MR_TYPE_ENUM] = _xdr_enum,
    [MR_TYPE_BITFIELD] = xdr_save_bitfield,
    [MR_TYPE_BOOL] = mr_xdr_bool,
    [MR_TYPE_INT8] = _xdr_int8_t,
    [MR_TYPE_UINT8] = _xdr_uint8_t,
    [MR_TYPE_INT16] = _xdr_int16_t,
    [MR_TYPE_UINT16] = _xdr_uint16_t,
    [MR_TYPE_INT32] = _xdr_int32_t,
    [MR_TYPE_UINT32] = _xdr_uint32_t,
    [MR_TYPE_INT64] = _xdr_int64_t,
    [MR_TYPE_UINT64] = _xdr_uint64_t,
    [MR_TYPE_INT128] = _xdr_uint128_t,
    [MR_TYPE_UINT128] = _xdr_uint128_t,
    [MR_TYPE_FLOAT] = xdr_float_,
    [MR_TYPE_COMPLEX_FLOAT] = xdr_complex_float,
    [MR_TYPE_DOUBLE] = xdr_double_,
    [MR_TYPE_COMPLEX_DOUBLE] = xdr_complex_double,
    [MR_TYPE_LONG_DOUBLE] = xdr_long_double_,
    [MR_TYPE_COMPLEX_LONG_DOUBLE] = xdr_complex_long_double,
    [MR_TYPE_CHAR] = _xdr_int8_t,
    [MR_TYPE_CHAR_ARRAY] = xdr_char_array_,
    [MR_TYPE_STRING] = xdr_save_string,
    [MR_TYPE_STRUCT] = xdr_none,
    [MR_TYPE_FUNC] = mr_xdr_pointer,
    [MR_TYPE_FUNC_TYPE] = mr_xdr_pointer,
    [MR_TYPE_ARRAY] = xdr_save_array,
    [MR_TYPE_POINTER] = xdr_save_pointer,
    [MR_TYPE_UNION] = xdr_save_union,
    [MR_TYPE_ANON_UNION] = xdr_save_union,
    [MR_TYPE_NAMED_ANON_UNION] = xdr_save_union,
  };

/**
 * DFS visitor that saves a node with the XDR handler of its type.
 * @param ptrs array with node descriptors
 * @param idx index of the node
 * @param level depth of the node
 * @param order DFS order, only pre-order is handled
 * @param context XDR stream
 * @return status
 */
static mr_status_t
xdr_save_node (mr_ptrdes_t * ptrs, mr_idx_t idx, int level, mr_dfs_order_t order, mr_ptr_t context)
{
  if (MR_DFS_PRE_ORDER != order)
    return (MR_SUCCESS);

  XDR * xdrs = context.ptr;

  xdr_handler_t save_handler = NULL;
  if ((ptrs[idx].mr_type >= 0) && (ptrs[idx].mr_type < MR_TYPE_LAST))
    save_handler = xdr_save_handler[ptrs[idx].mr_type];

  mr_ra_ptrdes_t mr_ra_ptrdes = { .ra = ptrs };
  if (save_handler)
    return (save_handler (xdrs, idx, &mr_ra_ptrdes));

  MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNSUPPORTED_NODE_TYPE, ptrs[idx].mr_type);
  return (MR_FAILURE);
}

/**
 * Public function. Save scheduler. Save any object into XDR stream.
 * @param xdrs XDR context structure
 * @param ptrs resizeable array with pointers descriptors
 * @return status
 */
mr_status_t
mr_xdr_save (XDR * xdrs, mr_ptrdes_t * ptrs)
{
  return (mr_ptrs_dfs (ptrs, xdr_save_node, xdrs));
}

/**
 * Init load handlers Table
 */
static xdr_handler_t xdr_load_handler[MR_TYPE_LAST] =
  {
    [MR_TYPE_NONE] = xdr_none,
    [MR_TYPE_VOID] = xdr_none,
    [MR_TYPE_ENUM] = _xdr_enum,
    [MR_TYPE_BITFIELD] = xdr_load_bitfield,
    [MR_TYPE_BOOL] = mr_xdr_bool,
    [MR_TYPE_INT8] = _xdr_int8_t,
    [MR_TYPE_UINT8] = _xdr_uint8_t,
    [MR_TYPE_INT16] = _xdr_int16_t,
    [MR_TYPE_UINT16] = _xdr_uint16_t,
    [MR_TYPE_INT32] = _xdr_int32_t,
    [MR_TYPE_UINT32] = _xdr_uint32_t,
    [MR_TYPE_INT64] = _xdr_int64_t,
    [MR_TYPE_UINT64] = _xdr_uint64_t,
    [MR_TYPE_INT128] = _xdr_uint128_t,
    [MR_TYPE_UINT128] = _xdr_uint128_t,
    [MR_TYPE_FLOAT] = xdr_float_,
    [MR_TYPE_COMPLEX_FLOAT] = xdr_complex_float,
    [MR_TYPE_DOUBLE] = xdr_double_,
    [MR_TYPE_COMPLEX_DOUBLE] = xdr_complex_double,
    [MR_TYPE_LONG_DOUBLE] = xdr_long_double_,
    [MR_TYPE_COMPLEX_LONG_DOUBLE] = xdr_complex_long_double,
    [MR_TYPE_CHAR] = _xdr_int8_t,
    [MR_TYPE_CHAR_ARRAY] = xdr_char_array_,
    [MR_TYPE_STRING] = xdr_load_string,
    [MR_TYPE_STRUCT] = xdr_load_struct,
    [MR_TYPE_FUNC] = mr_xdr_pointer,
    [MR_TYPE_FUNC_TYPE] = mr_xdr_pointer,
    [MR_TYPE_ARRAY] = xdr_load_array,
    [MR_TYPE_POINTER] = xdr_load_pointer,
    [MR_TYPE_UNION] = xdr_load_union,
    [MR_TYPE_ANON_UNION] = xdr_load_union,
    [MR_TYPE_NAMED_ANON_UNION] = xdr_load_union,
  };
