#include <yaml.h>
#include <metaresc.h>
#include <mr_load.h>

/**
 * Makes the targets of references valid when the document refers to nodes
 * by position: a reference to an index that no node declares marks the
 * node at that position as referenced.
 * @param ptrs array with descriptors of loaded data
 * @return status, failure if two nodes have the same reference index or out of memory
 */
static mr_status_t
add_missed_crossrefs (mr_ra_ptrdes_t * ptrs)
{
  mr_idx_t i, count = ptrs->size / sizeof (ptrs->ra[0]);
  mr_ref_idx_set_t set;
  mr_status_t status = MR_SUCCESS;

  /* reports nodes with the same reference index, mr_set_crossrefs is not reached then */
  if (MR_SUCCESS != mr_ref_idx_set_new (&set, ptrs))
    return (MR_FAILURE);

  for (i = 1; i < count; ++i)
    if (ptrs->ra[i].flags & (MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE))
      {
        mr_idx_t ref_idx = ptrs->ra[i].first_child;
        if ((ref_idx != MR_NULL_IDX) && (ref_idx < count) && (ptrs->ra[ref_idx].idx == MR_NULL_IDX) &&
            (MR_NULL_IDX == mr_ref_idx_set_find (&set, ref_idx)))
          {
            ptrs->ra[ref_idx].idx = ref_idx;
            ptrs->ra[ref_idx].flags |= MR_IS_REFERENCED;
            status = mr_ref_idx_set_add (&set, ref_idx);
            if (MR_SUCCESS != status)
              break;
          }
      }

  mr_ref_idx_set_free (&set);
  return (status);
}

/**
 * Adds a node for a YAML scalar, sequence or mapping. Aliases are parsed
 * into references or the NULL marker, anchors into reference indexes, the
 * value is stored as a string. The node takes over the buffer that libyaml
 * allocated for the value, it is released with the values of the nodes.
 * @param ptrs array with descriptors of loaded data
 * @param parent index of the parent node, set to the new node if it opens a collection
 * @param name_fd field descriptor of the key or NULL
 * @param value scalar value of the event or NULL, reset to NULL when the node takes it over
 * @param anchor anchor of the node or NULL
 * @param alias alias of the node or NULL
 * @param unnamed true for elements of sequences
 * @return status
 */
/**
 * Parses an anchor or an alias of a reference: a prefix and a node index.
 * @param text anchor or alias
 * @param prefix expected prefix, MR_REF_IDX, MR_REF or MR_REF_CONTENT
 * @param idx receives the index
 * @return 1 if the text has the prefix and a valid index, 0 if the text does
 * not have the prefix and a number, -1 if the index is out of range
 */
static int
yaml_parse_anchor (char * text, char * prefix, mr_idx_t * idx)
{
  size_t length = strlen (prefix);
  if ((0 != strncmp (text, prefix, length)) || ('_' != text[length]))
    return (0);
  text += length + 1;
  if (!isdigit ((unsigned char)*text))
    return (0);
  char * tail = NULL;
  if (MR_SUCCESS != mr_parse_idx (text, &tail, idx))
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_READ_REF, text);
      return (-1);
    }
  return ((0 == *tail) ? 1 : 0);
}

static mr_status_t
yaml_add_node (mr_ra_ptrdes_t * ptrs, mr_idx_t * parent, mr_fd_t * name_fd, yaml_char_t ** value, char * anchor, char * alias, bool unnamed)
{
  mr_idx_t prop_value = 0;
  mr_idx_t idx = mr_add_ptr_to_list (ptrs);
  if (MR_NULL_IDX == idx)
    return (MR_FAILURE);
  if (MR_SUCCESS != mr_load_add_child (ptrs, *parent, idx))
    return (MR_FAILURE);

  ptrs->ra[idx].flags = unnamed ? MR_IS_UNNAMED : MR_NO_FLAGS;
  ptrs->ra[idx].fdp = name_fd;
  
  if (value)
    {
      ptrs->ra[idx].value_type = MR_VT_EXTERNAL_STRING;
      ptrs->ra[idx].vt_string = (char*)*value;
      *value = NULL; /* yaml_event_delete must not free the buffer */
    }

  if (alias)
    {
      int content = yaml_parse_anchor (alias, MR_REF_CONTENT, &prop_value);
      int ref = (0 == content) ? yaml_parse_anchor (alias, MR_REF_IDX, &prop_value) : 0;
      if ((content < 0) || (ref < 0))
        return (MR_FAILURE);
      if (content > 0)
        {
          ptrs->ra[idx].first_child = prop_value;
          ptrs->ra[idx].flags |= MR_IS_CONTENT_REFERENCE;
        }
      else if (ref > 0)
        {
          ptrs->ra[idx].first_child = prop_value;
          ptrs->ra[idx].flags |= MR_IS_REFERENCE;
        }
      else if (strcmp (alias, MR_ISNULL) == 0)
        ptrs->ra[idx].flags |= MR_IS_NULL;
      else
        MR_MESSAGE (MR_LL_WARN, MR_MESSAGE_READ_REF, alias);
    }

  if (anchor)
    {
      int ref = yaml_parse_anchor (anchor, MR_REF_IDX, &prop_value);
      if (ref < 0)
        return (MR_FAILURE);
      if (ref > 0)
        {
          ptrs->ra[idx].idx = prop_value;
          ptrs->ra[idx].flags |= MR_IS_REFERENCED;
        }
      else
        MR_MESSAGE (MR_LL_WARN, MR_MESSAGE_READ_REF, anchor);
    }

  if ((NULL == value) && (NULL == alias))
    *parent = idx;
  return (MR_SUCCESS);
}

/**
 * Checks the nesting of the events of a document.
 * @param valid false if the events do not make a document of an object
 * @return status, a failure is reported
 */
static mr_status_t
yaml_check_structure (bool valid)
{
  if (valid)
    return (MR_SUCCESS);
  MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_YAML_ERROR, "unexpected structure of the document");
  return (MR_FAILURE);
}

/**
 * Parses a YAML document into node descriptors.
 * @param str YAML text
 * @param ptrs array that receives node descriptors
 * @return status
 */
mr_status_t
mr_yaml_load (char * str, mr_load_t * load)
{
  mr_ra_ptrdes_t * ptrs = &load->ptrs;
  yaml_parser_t parser;
  mr_status_t status;
  mr_idx_t parent = MR_NULL_IDX;

  if (NULL == str)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNEXPECTED_NULL_POINTER);
      return (MR_FAILURE);
    }
  
  status = yaml_parser_initialize (&parser) ? MR_SUCCESS : MR_FAILURE;
  if (MR_SUCCESS == status)
    {
      bool done = false;
      yaml_parser_set_input_string (&parser, (unsigned char *)str, strlen (str));

      while (!done && (MR_SUCCESS == status))
        {
          yaml_event_t event;
          status = yaml_parser_parse (&parser, &event) ? MR_SUCCESS : MR_FAILURE;
          if (MR_SUCCESS != status)
            break;
      
          switch (event.type)
            {
            case YAML_SCALAR_EVENT:
              if (parent != MR_NULL_IDX)
                if (!(ptrs->ra[parent].flags & MR_IS_UNNAMED))
                  {
                    mr_fd_t * name_fdp = mr_get_any_fd_by_name ((char*)event.data.scalar.value, NULL);
                    if (NULL == name_fdp)
                      {
                        MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNKNOWN_FIELD_NAME, (char*)event.data.scalar.value);
                        status = MR_FAILURE;
                        break;
                      }
                    yaml_event_delete (&event);

                    status = yaml_parser_parse (&parser, &event) ? MR_SUCCESS : MR_FAILURE;
                    if (MR_SUCCESS != status)
                      break;

                    switch (event.type)
                      {
                      case YAML_SCALAR_EVENT:
                        status = yaml_add_node (ptrs, &parent, name_fdp, &event.data.scalar.value, (char*)event.data.scalar.anchor, NULL, false);
                        break;
                      case YAML_MAPPING_START_EVENT:
                        status = yaml_add_node (ptrs, &parent, name_fdp, NULL, (char*)event.data.scalar.anchor, NULL, false);
                        break;
                      case YAML_SEQUENCE_START_EVENT:
                        status = yaml_add_node (ptrs, &parent, name_fdp, NULL, (char*)event.data.scalar.anchor, NULL, true);
			break;
                      case YAML_ALIAS_EVENT:
                        status = yaml_add_node (ptrs, &parent, name_fdp, NULL, NULL, (char*)event.data.alias.anchor, false);
                        break;
                      default:
                        status = yaml_check_structure (false);
                        break;
                      }
                    break;
                  }

              status = yaml_add_node (ptrs, &parent, NULL, &event.data.scalar.value, (char*)event.data.scalar.anchor, NULL, true);
              break;

            case YAML_ALIAS_EVENT:
              status = yaml_add_node (ptrs, &parent, NULL, NULL, NULL, (char*)event.data.alias.anchor, true);
              break;

            case YAML_MAPPING_START_EVENT:
              status = yaml_add_node (ptrs, &parent, NULL, NULL, (char*)event.data.mapping_start.anchor, NULL, false);
              break;

            case YAML_MAPPING_END_EVENT:
              if (parent == MR_NULL_IDX)
                status = yaml_check_structure (false);
              else
                {
                  status = yaml_check_structure (!(ptrs->ra[parent].flags & MR_IS_UNNAMED));
                  parent = ptrs->ra[parent].parent;
                }
              break;

            case YAML_SEQUENCE_START_EVENT:
              status = yaml_add_node (ptrs, &parent, NULL, NULL, (char*)event.data.sequence_start.anchor, NULL, true);
              break;

            case YAML_SEQUENCE_END_EVENT:
              if (parent == MR_NULL_IDX)
                status = yaml_check_structure (false);
              else
                {
                  status = yaml_check_structure (ptrs->ra[parent].flags & MR_IS_UNNAMED);
                  parent = ptrs->ra[parent].parent;
                }
              break;

            case YAML_STREAM_END_EVENT:
              done = true;
              __attribute__ ((fallthrough));
            case YAML_STREAM_START_EVENT:
            case YAML_DOCUMENT_START_EVENT:
            case YAML_DOCUMENT_END_EVENT:
              status = yaml_check_structure (MR_NULL_IDX == parent);
              break;

            case YAML_NO_EVENT:
              break;
            }

          yaml_event_delete (&event);
        }

      if (parser.error != YAML_NO_ERROR)
        {
          MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_YAML_ERROR, parser.problem ? parser.problem : "parser failed");
          status = MR_FAILURE;
        }
      
      yaml_parser_delete (&parser);
    }
  else
    MR_MESSAGE (MR_LL_FATAL, MR_MESSAGE_OUT_OF_MEMORY);

  if (MR_SUCCESS == status)
    status = add_missed_crossrefs (ptrs);

  return (status);
}
