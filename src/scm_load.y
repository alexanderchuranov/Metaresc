/* -*- C -*- */
/* I hate this bloody country. Smash. */
/* This file is a part of Metaresc project */

%code top {
#include <stdio.h>

#define MR_SCM_DEBUG 0
  /* Pass the argument to yyparse through to yylex. */
#define MR_SCM_LTYPE mr_token_lloc_t
#define MR_SCANNER_CONTEXT (mr_scm_get_extra (scanner))
#define mr_scm_error MR_PARSE_ERROR

#include <metaresc.h>
#include <mr_stringify.h>
#include <lexer.h>
#include <mr_value.h>
#include <scm_load.tab.h>
#define YYSTYPE MR_SCM_STYPE
#define YYLTYPE MR_SCM_LTYPE
#include <scm_load.lex.h>

#define SIZEOF_QUOTE_CHAR (sizeof ("\"") - sizeof (""))

#if MR_SCM_DEBUG
  __attribute__ ((constructor)) void init_scm_debug (void) { mr_scm_debug = 1; }
#endif /* MR_SCM_DEBUG */
 }

%code {
  /* public: pointers on functions are serialized by the names that dladdr resolves */
  size_t
    scm_unquote_str (mr_substr_t * src, mr_substr_t * dst)
  {
    typeof (src->length) i, length;

    if (NULL == src->str)
      {
        MR_UNQUOTE_END (dst, 0);
        return (0);
      }
  
    length = 0;
    for (i = 0; i < src->length; ++i)
      {
        if ('\\' == src->str[i])
          {
            int c = mr_unesc_char_map[(unsigned char)src->str[++i]];
            uint32_t code;
            size_t digits;
            if (c)
              MR_UNQUOTE_PUT (dst, length, c);
            /* save writes characters as \x%02x; the closing ';' is skipped only if it is there */
            else if (('x' == src->str[i]) && ((digits = mr_scan_digits (src, i + 1, 16, 2, &code)) > 0))
              {
                i += digits; /* one more +1 in the loop */
                if ((i + 1 < src->length) && (';' == src->str[i + 1]))
                  ++i;
                MR_UNQUOTE_PUT (dst, length, code);
              }
            else
              MR_UNQUOTE_PUT (dst, length, src->str[i]);
          }
        else
          MR_UNQUOTE_PUT (dst, length, src->str[i]);
      }
    MR_UNQUOTE_END (dst, length);
    return (length);
  }
 
 }

%define api.prefix {mr_scm_}
%define api.pure full
%param {void * scanner}
%locations

%initial-action {
  /* the nodes refer to substrings of the parsed string, which are decoded when they are loaded */
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  scanner_ctx->load->str = scanner_ctx->str;
  scanner_ctx->load->unquote = scm_unquote_str;
}

 /* generate include-file with symbols and types */
%defines

 /* a more advanced semantic type */
%union {
  mr_value_t value;
  mr_substr_t string;
  struct {
    mr_substr_t id;
    mr_idx_t ivalue;
  } id_ivalue;
}

/* Bison declarations.  */
%token <string> TOK_SCM_VALUE TOK_SCM_ID TOK_SCM_STRING
%token <value> TOK_SCM_CHAR TOK_SCM_NUMBER
%token <id_ivalue> TOK_SCM_ID_IVALUE
%token TOK_SCM_FALSE TOK_SCM_WS TOK_SCM_LPARENTHESIS TOK_SCM_RPARENTHESIS TOK_SCM_LBRACKETS TOK_SCM_RBRACKETS TOK_SCM_DOT TOK_SCM_ERROR

%start ws_scm_ws

%% /* The grammar follows.  */

ws_scm_ws: ws scm ws

scm: start_node scm_stmt {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  scanner_ctx->parent = scanner_ctx->load->ptrs.ra[scanner_ctx->parent].parent;
  (void)mr_scm_nerrs; /* workaround compiler warning: variable 'mr_scm_nerrs' set but not used */
 }

start_node: { 
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  mr_idx_t idx = mr_add_ptr_to_list (&scanner_ctx->load->ptrs);
  if (MR_NULL_IDX == idx)
    { YYERROR; }
  if (MR_SUCCESS != mr_load_add_child (&scanner_ctx->load->ptrs, scanner_ctx->parent, idx))
    { YYERROR; }
  scanner_ctx->parent = idx;
}

scm_stmt:
value
| TOK_SCM_ID_IVALUE scm_stmt {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  if ($1.id.str && $1.id.length)
    {
      if (0 == mr_substrcmp (MR_REF, &$1.id))
        {
          if (MR_SUCCESS != mr_load_set_reference (&scanner_ctx->load->ptrs, scanner_ctx->parent, $1.ivalue, MR_IS_REFERENCE))
            { YYERROR; }
        }
      else if (0 == mr_substrcmp (MR_REF_CONTENT, &$1.id))
        {
          if (MR_SUCCESS != mr_load_set_reference (&scanner_ctx->load->ptrs, scanner_ctx->parent, $1.ivalue, MR_IS_CONTENT_REFERENCE))
            { YYERROR; }
        }
      else if (0 == mr_substrcmp (MR_REF_IDX, &$1.id))
        {
          scanner_ctx->load->ptrs.ra[scanner_ctx->parent].idx = $1.ivalue;
          scanner_ctx->load->ptrs.ra[scanner_ctx->parent].flags |= MR_IS_REFERENCED;
        }
    }
}

value:
compaund
| named_node
| TOK_SCM_CHAR {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  mr_status_t status = mr_value_to_mr_ptrdes (&scanner_ctx->load->ptrs.ra[scanner_ctx->parent], &$1, scanner_ctx->str);
  if (MR_SUCCESS != status)
    { YYERROR; }
}
| TOK_SCM_NUMBER {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  mr_status_t status = mr_value_to_mr_ptrdes (&scanner_ctx->load->ptrs.ra[scanner_ctx->parent], &$1, scanner_ctx->str);
  if (MR_SUCCESS != status)
    { YYERROR; }
}
| TOK_SCM_STRING {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  if (MR_SUCCESS != mr_load_set_substr (&scanner_ctx->load->ptrs, scanner_ctx->parent, $1.str - scanner_ctx->buf, $1.length))
    { YYERROR; }
}
| TOK_SCM_FALSE {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  scanner_ctx->load->ptrs.ra[scanner_ctx->parent].flags |= MR_IS_NULL;
  scanner_ctx->load->ptrs.ra[scanner_ctx->parent].value_type = MR_VT_INTPTR;
  scanner_ctx->load->ptrs.ra[scanner_ctx->parent].vt_intptr = 0;
}

compaund: TOK_SCM_LPARENTHESIS list TOK_SCM_RPARENTHESIS

list: | scm ws list

named_node: TOK_SCM_LPARENTHESIS TOK_SCM_ID TOK_SCM_DOT value TOK_SCM_RPARENTHESIS {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  $2.str[$2.length] = 0;
  scanner_ctx->load->ptrs.ra[scanner_ctx->parent].fdp = mr_get_any_fd_by_name ($2.str, NULL);
  if (NULL == scanner_ctx->load->ptrs.ra[scanner_ctx->parent].fdp)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNKNOWN_FIELD_NAME, $2.str);
      YYERROR;
    }
}

ws: | TOK_SCM_WS

%%

MR_LOAD_FUNC (scm);
