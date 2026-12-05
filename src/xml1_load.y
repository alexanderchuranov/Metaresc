/* -*- C -*- */
/* I hate this bloody country. Smash. */
/* This file is a part of Metaresc project */

%code top {
#include <stdio.h>

#define MR_XML1_DEBUG 0
  /* Pass the argument to yyparse through to yylex. */
#define MR_XML1_LTYPE mr_token_lloc_t
#define MR_SCANNER_CONTEXT (mr_xml1_get_extra (scanner))
#define mr_xml1_error MR_PARSE_ERROR

#include <metaresc.h>
#include <lexer.h>
#include <xml1_load.tab.h>
#define YYSTYPE MR_XML1_STYPE
#define YYLTYPE MR_XML1_LTYPE
#include <xml1_load.lex.h>
 }

%code {
  static inline mr_status_t load_idx (mr_substr_t * substr, mr_idx_t * idx, mr_ptrdes_flags_t * flags, mr_ptrdes_flags_t flag)
  {
    char * end = &substr->str[substr->length];
    char * tail = NULL;
    /* a node is either a reference or a content reference */
    if ((flag & (MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE)) && (*flags & (MR_IS_REFERENCE | MR_IS_CONTENT_REFERENCE)))
      {
        MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_REFERENCE_TWICE);
        return (MR_FAILURE);
      }
    bool parsed = (MR_SUCCESS == mr_parse_idx (substr->str, &tail, idx));
    if (parsed)
      {
        while ((tail < end) && isspace (*tail))
          ++tail;
        parsed = (tail >= end);
      }
    if (!parsed)
      {
        char value[1 << 6];
        size_t length = MR_MIN (substr->length, sizeof (value) - 1);
        memcpy (value, substr->str, length);
        value[length] = 0;
        MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_READ_REF, value);
        return (MR_FAILURE);
      }
    *flags |= flag;
    return (MR_SUCCESS);
  }
 }

/* a more advanced semantic type */
%union {
  mr_substr_t string;
}

%define api.prefix {mr_xml1_}
%define api.pure full
%param {void * scanner}
%locations

%initial-action {
  /* the nodes refer to substrings of the parsed string, which are decoded when they are loaded */
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  scanner_ctx->load->unquote = xml_unquote_string;
}


 /* generate include-file with symbols and types */
%defines

 /* Bison declarations.  */
%token <string> TOK_XML_OPEN_TAG TOK_XML_CLOSE_TAG TOK_XML_CLOSE_EMPTY_TAG TOK_XML_CONTENT TOK_XML_ID TOK_XML_PROP_VALUE
%token TOK_XML_DOC_OPEN_TAG TOK_XML_DOC_CLOSE_TAG TOK_XML_WS TOK_XML_ASSIGN TOK_XML_ERROR

%start xml

%% /* The grammar follows. */

xml: TOK_XML_DOC_OPEN_TAG doc_properties TOK_XML_DOC_CLOSE_TAG tag

doc_properties: | doc_properties TOK_XML_WS TOK_XML_ID TOK_XML_ASSIGN TOK_XML_PROP_VALUE

tag: start_tag TOK_XML_OPEN_TAG properties TOK_XML_CLOSE_EMPTY_TAG {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  size_t i;

  for (i = 0; i < $4.length; ++i)
    if (!isspace ($4.str[i]))
      break;
  if (i < $4.length)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNEXPECTED_CHARS_AFTER_CLOSING_TAG);
      YYERROR;
    }

  for (i = 0; i < $2.length; ++i)
    if (':' == $2.str[i])
      break;
  if (i < $2.length)
    {
      $2.length -= i + 1;
      $2.str += i + 1;
    }

  $2.str[$2.length] = 0;
  scanner_ctx->load->ptrs.ra[scanner_ctx->parent].fdp = mr_get_any_fd_by_name ($2.str, NULL);
  if (NULL == scanner_ctx->load->ptrs.ra[scanner_ctx->parent].fdp)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNKNOWN_FIELD_NAME, $2.str);
      YYERROR;
    }

  scanner_ctx->load->ptrs.ra[scanner_ctx->parent].value_type = MR_VT_UNALLOCATED_STRING;
  scanner_ctx->load->ptrs.ra[scanner_ctx->parent].vt_string = "";
  
  scanner_ctx->parent = scanner_ctx->load->ptrs.ra[scanner_ctx->parent].parent;
 }
| start_tag TOK_XML_OPEN_TAG properties TOK_XML_CONTENT nested_tags TOK_XML_CLOSE_TAG TOK_XML_CONTENT {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  size_t i;

  if (($2.length != $6.length) || (0 != strncmp ($2.str, $6.str, $2.length)))
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_TAGS_DONT_MATCH);
      YYERROR;
    }

  for (i = 0; i < $7.length; ++i)
    if (!isspace ($7.str[i]))
      break;
  if (i < $7.length)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNEXPECTED_CHARS_AFTER_CLOSING_TAG);
      YYERROR;
    }

  for (i = 0; i < $2.length; ++i)
    if (':' == $2.str[i])
      break;
  if (i < $2.length)
    {
      $2.length -= i + 1;
      $2.str += i + 1;
    }

  $2.str[$2.length] = 0;
  scanner_ctx->load->ptrs.ra[scanner_ctx->parent].fdp = mr_get_any_fd_by_name ($2.str, NULL);
  /* root node might have name that do not match any field registered in library */
  if ((NULL == scanner_ctx->load->ptrs.ra[scanner_ctx->parent].fdp) && (scanner_ctx->parent != 1))
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNKNOWN_FIELD_NAME, $2.str);
      YYERROR;
    }

  if (MR_SUCCESS != mr_load_set_substr (&scanner_ctx->load->ptrs, scanner_ctx->parent, $4.str - scanner_ctx->buf, $4.length))
    { YYERROR; }

  scanner_ctx->parent = scanner_ctx->load->ptrs.ra[scanner_ctx->parent].parent;
 }

start_tag: { 
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  mr_idx_t idx = mr_add_ptr_to_list (&scanner_ctx->load->ptrs);
  if (MR_NULL_IDX == idx)
    { YYERROR; }
  if (MR_SUCCESS != mr_load_add_child (&scanner_ctx->load->ptrs, scanner_ctx->parent, idx))
    { YYERROR; }
  scanner_ctx->parent = idx;
  (void)mr_xml1_nerrs; /* workaround compiler warning: variable 'mr_xml1_nerrs' set but not used */
}

nested_tags: | nested_tags tag

properties: | properties TOK_XML_WS TOK_XML_ID TOK_XML_ASSIGN TOK_XML_PROP_VALUE {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  mr_status_t status = MR_SUCCESS;

  if (0 == mr_substrcmp (MR_REF_IDX, &$3))
    status = load_idx (&$5, &scanner_ctx->load->ptrs.ra[scanner_ctx->parent].idx, &scanner_ctx->load->ptrs.ra[scanner_ctx->parent].flags, MR_IS_REFERENCED);
  else if (0 == mr_substrcmp (MR_REF, &$3))
    status = load_idx (&$5, &scanner_ctx->load->ptrs.ra[scanner_ctx->parent].first_child, &scanner_ctx->load->ptrs.ra[scanner_ctx->parent].flags, MR_IS_REFERENCE);
  else if (0 == mr_substrcmp (MR_REF_CONTENT, &$3))
    status = load_idx (&$5, &scanner_ctx->load->ptrs.ra[scanner_ctx->parent].first_child, &scanner_ctx->load->ptrs.ra[scanner_ctx->parent].flags, MR_IS_CONTENT_REFERENCE);
  else if (0 == mr_substrcmp (MR_ISNULL, &$3))
    scanner_ctx->load->ptrs.ra[scanner_ctx->parent].flags |= MR_IS_NULL;

  if (status != MR_SUCCESS)
    { YYERROR; }
}

%%

MR_LOAD_FUNC (xml1);
