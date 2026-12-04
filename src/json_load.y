/* -*- C -*- */
/* I hate this bloody country. Smash. */
/* This file is a part of Metaresc project */

%code top {
#include <stdio.h>
#include <stdbool.h>

#define MR_JSON_DEBUG 0
  /* Pass the argument to yyparse through to yylex. */
#define MR_JSON_LTYPE mr_token_lloc_t
#define MR_SCANNER_CONTEXT (mr_json_get_extra (scanner))
#define mr_json_error MR_PARSE_ERROR

#include <metaresc.h>
#include <mr_stringify.h>
#include <lexer.h>
#include <mr_value.h>
#include <json_load.tab.h>
#define YYSTYPE MR_JSON_STYPE
#define YYLTYPE MR_JSON_LTYPE
#include <json_load.lex.h>

 }

%code {

  /* public: pointers on functions are serialized by the names that dladdr resolves */
  size_t
    json_unquote_str (mr_substr_t * src, mr_substr_t * dst)
  {
    typeof (src->length) i, length = 0;

    if (NULL == src->str)
      {
        MR_UNQUOTE_END (dst, 0);
        return (0);
      }

    for (i = 0; i < src->length; ++i)
      {
	if ('\\' == src->str[i])
	  {
	    int c = mr_unesc_char_map[(unsigned char)src->str[++i]];
	    uint32_t code;
	    size_t digits;
	    if (c > 0)
	      MR_UNQUOTE_PUT (dst, length, c);
	    else if (('u' == src->str[i]) && ((digits = mr_scan_digits (src, i + 1, 16, 4, &code)) > 0))
	      {
		i += digits; /* one more +1 in the loop */
		/* a character above U+FFFF is a pair of surrogates \uD8xx\uDCxx */
		if ((code >= 0xD800) && (code < 0xDC00) && (i + 2 < src->length)
		    && ('\\' == src->str[i + 1]) && ('u' == src->str[i + 2]))
		  {
		    uint32_t low;
		    size_t low_digits = mr_scan_digits (src, i + 3, 16, 4, &low);
		    if ((low_digits > 0) && (low >= 0xDC00) && (low < 0xE000))
		      {
			code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
			i += low_digits + 2; /* the escape of the low surrogate */
		      }
		  }
		/* the code point is written in UTF-8, which is not longer than the escape */
		MR_UNQUOTE_PUT_UTF8 (dst, length, code);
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

%define api.prefix {mr_json_}
%define api.pure full
%param {void * scanner}
%locations

%initial-action {
  /* the nodes refer to substrings of the parsed string, which are decoded when they are loaded */
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  scanner_ctx->load->str = scanner_ctx->str;
  scanner_ctx->load->unquote = json_unquote_str;
}

 /* generate include-file with symbols and types */
%defines

 /* a more advanced semantic type */
%union {
  mr_value_t value;
  mr_substr_t string;
}

/* Bison declarations.  */
%token <value> TOK_JSON_NUMBER
%token <string> TOK_JSON_STRING
%token TOK_JSON_SEMICOLON TOK_JSON_LBRACE TOK_JSON_RBRACE TOK_JSON_LBRACKET TOK_JSON_RBRACKET TOK_JSON_COMMA TOK_JSON_NULL TOK_JSON_ERROR

%start json

%% /* The grammar follows.  */

json: element

element: start_node value {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  scanner_ctx->parent = scanner_ctx->load->ptrs.ra[scanner_ctx->parent].parent;
  (void)mr_json_nerrs; /* workaround compiler warning: variable 'mr_json_nerrs' set but not used */
 }

start_node: { 
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  mr_idx_t idx = mr_add_ptr_to_list (&scanner_ctx->load->ptrs);
  if (MR_NULL_IDX == idx)
    { YYERROR; }
  if (MR_SUCCESS != mr_load_add_child (&scanner_ctx->load->ptrs, scanner_ctx->parent, idx))
    { YYERROR; }
  scanner_ctx->parent = idx;
  scanner_ctx->load->ptrs.ra[idx].idx = idx;
}

value: object | array
| TOK_JSON_STRING {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  if (MR_SUCCESS != mr_load_set_substr (&scanner_ctx->load->ptrs, scanner_ctx->parent, $1.str - scanner_ctx->buf, $1.length))
    { YYERROR; }
 }
| TOK_JSON_NUMBER {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  mr_status_t status = mr_value_to_mr_ptrdes (&scanner_ctx->load->ptrs.ra[scanner_ctx->parent], &$1, scanner_ctx->str);
  if (MR_SUCCESS != status)
    { YYERROR; }
 }
| TOK_JSON_NULL {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  scanner_ctx->load->ptrs.ra[scanner_ctx->parent].flags |= MR_IS_NULL;
  scanner_ctx->load->ptrs.ra[scanner_ctx->parent].value_type = MR_VT_INTPTR;
  scanner_ctx->load->ptrs.ra[scanner_ctx->parent].vt_intptr = 0;
 }

object: TOK_JSON_LBRACE TOK_JSON_RBRACE
| TOK_JSON_LBRACE members TOK_JSON_RBRACE

members: member | member TOK_JSON_COMMA members

member: TOK_JSON_STRING TOK_JSON_SEMICOLON element {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  mr_idx_t idx = mr_last_child_for_parent (&scanner_ctx->load->ptrs, scanner_ctx->parent);
  if (MR_NULL_IDX == idx)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_INTERNAL_PARSER_ERROR);
      YYERROR;
    }

  $1.str[$1.length] = 0;
  scanner_ctx->load->ptrs.ra[idx].fdp = mr_get_any_fd_by_name ($1.str, NULL);
  if (NULL == scanner_ctx->load->ptrs.ra[idx].fdp)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNKNOWN_FIELD_NAME, $1.str);
      YYERROR;
    }
}

array: TOK_JSON_LBRACKET TOK_JSON_RBRACKET
| TOK_JSON_LBRACKET elements TOK_JSON_RBRACKET

elements: element | element TOK_JSON_COMMA elements

%%

MR_LOAD_FUNC (json);
