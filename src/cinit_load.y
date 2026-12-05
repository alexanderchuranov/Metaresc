/* -*- C -*- */
/* I hate this bloody country. Smash. */
/* This file is a part of Metaresc project */

%code top {
#include <stdio.h>
#include <stdbool.h>

#define MR_CINIT_DEBUG 0
  /* Pass the argument to yyparse through to yylex. */
#define MR_CINIT_LTYPE mr_token_lloc_t
#define MR_SCANNER_CONTEXT (mr_cinit_get_extra (scanner))
#define mr_cinit_error MR_PARSE_ERROR

#include <metaresc.h>
#include <mr_ic.h>
#include <mr_stringify.h>
#include <lexer.h>
#include <mr_value.h>
#include <cinit_load.tab.h>
#define YYSTYPE MR_CINIT_STYPE
#define YYLTYPE MR_CINIT_LTYPE
#include <cinit_load.lex.h>

 }

%code {

/*
  A failed operation without a result, its operands have wrong types, fails
  the parse, so it is reported once. A division by zero has a zero result, and
  the document is loaded.
*/
#define MR_CINIT_OP(OP_NAME, RESULT, LEFT, RIGHT) ({			\
      if (MR_SUCCESS != mr_value_ ## OP_NAME (&(RESULT), &(LEFT), &(RIGHT))) \
        if (MR_VT_VOID == (RESULT).value_type)				\
          YYERROR;							\
    })

  /* public: pointers on functions are serialized by the names that dladdr resolves */
  size_t
    cinit_unquote_str (mr_substr_t * src, mr_substr_t * dst)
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
	    if (c > 0)
	      MR_UNQUOTE_PUT (dst, length, c);
	    /* an octal escape has at most 3 digits, as in C and as save writes it */
	    else if ((digits = mr_scan_digits (src, i, 8, 3, &code)) > 0)
	      {
		i += digits - 1; /* one more +1 in the loop */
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

%define api.prefix {mr_cinit_}
%define api.pure full
%param {void * scanner}
%locations

%initial-action {
  /* the nodes refer to substrings of the parsed string, which are decoded when they are loaded */
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  scanner_ctx->load->unquote = cinit_unquote_str;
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
%token <id_ivalue> TOK_CINIT_ID_IVALUE
%token <value> TOK_CINIT_NUMBER
%token <string> TOK_CINIT_FIELD_PREFIX TOK_CINIT_FIELD_CAST TOK_CINIT_STRING TOK_CINIT_CHAR TOK_CINIT_ID
%token TOK_CINIT_NULL TOK_CINIT_DOT TOK_CINIT_ASSIGN TOK_CINIT_LBRACE TOK_CINIT_RBRACE TOK_CINIT_LPAREN TOK_CINIT_RPAREN TOK_CINIT_COMMA TOK_CINIT_ERROR

%left TOK_CINIT_BIT_OR TOK_CINIT_BIT_AND TOK_CINIT_BIT_XOR
%left TOK_CINIT_PLUS TOK_CINIT_MINUS
%left TOK_CINIT_MUL TOK_CINIT_DIV TOK_CINIT_MOD
%precedence NEG 
%type <value> expr

%start cinit

%% /* The grammar follows.  */

cinit: start_node cinit_stmt {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  scanner_ctx->parent = scanner_ctx->load->ptrs.ra[scanner_ctx->parent].parent;
  (void)mr_cinit_nerrs; /* workaround compiler warning variable: 'mr_cinit_nerrs' set but not used */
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

cinit_stmt:
casted_value
| TOK_CINIT_ID_IVALUE cinit_stmt {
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

casted_value:
value
| TOK_CINIT_FIELD_CAST value {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  char * type = $1.str;
  type[$1.length] = 0;

  if (strcmp (type, "void") != 0)
    {
      mr_td_t * tdp = mr_get_td_by_name_internal (type);
      if (NULL == tdp)
        {
          MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_NO_TYPE_DESCRIPTOR, type);
          YYERROR;
        }
      else
        {
          scanner_ctx->load->ptrs.ra[scanner_ctx->parent].flags |= MR_IS_TYPED;
          scanner_ctx->load->ptrs.ra[scanner_ctx->parent].fdp = &tdp->mr_ptr_fd; /* for mr_ptr_t union we get name of union member from type cast */
        }
    }
}

value:
compaund
| expr {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  mr_status_t status = mr_value_to_mr_ptrdes (&scanner_ctx->load->ptrs.ra[scanner_ctx->parent], &$1, scanner_ctx->load->str);
  if (MR_SUCCESS != status)
    { YYERROR; }
}
| TOK_CINIT_STRING {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  if (MR_SUCCESS != mr_load_set_substr (&scanner_ctx->load->ptrs, scanner_ctx->parent, $1.str - scanner_ctx->buf, $1.length))
    { YYERROR; }
}
| TOK_CINIT_NULL {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  scanner_ctx->load->ptrs.ra[scanner_ctx->parent].flags |= MR_IS_NULL;
  scanner_ctx->load->ptrs.ra[scanner_ctx->parent].value_type = MR_VT_INTPTR;
  scanner_ctx->load->ptrs.ra[scanner_ctx->parent].vt_intptr = 0;
}

expr:
expr TOK_CINIT_PLUS expr { MR_CINIT_OP (add, $$, $1, $3); }
| expr TOK_CINIT_MINUS expr { MR_CINIT_OP (sub, $$, $1, $3); }
| expr TOK_CINIT_MUL expr { MR_CINIT_OP (mul, $$, $1, $3); }
| expr TOK_CINIT_DIV expr { MR_CINIT_OP (div, $$, $1, $3); }
| expr TOK_CINIT_MOD expr { MR_CINIT_OP (mod, $$, $1, $3); }
| expr TOK_CINIT_BIT_OR expr { MR_CINIT_OP (bit_or, $$, $1, $3); }
| expr TOK_CINIT_BIT_AND expr { MR_CINIT_OP (bit_and, $$, $1, $3); }
| expr TOK_CINIT_BIT_XOR expr { MR_CINIT_OP (bit_xor, $$, $1, $3); }
| TOK_CINIT_MINUS expr %prec NEG { $$ = $2; mr_value_neg (&$$); }
| TOK_CINIT_PLUS expr %prec NEG { $$ = $2; }
| TOK_CINIT_NUMBER { $$ = $1; }
| TOK_CINIT_LPAREN expr TOK_CINIT_RPAREN { $$ = $2; }
| TOK_CINIT_CHAR {
  if ($1.length > sizeof ("\\000"))
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_READ_CHAR, $1.str);
      YYERROR;
    }

  char vt_char_str[$1.length + sizeof (char)];
  vt_char_str[0] = 0;
  mr_substr_t dst = { .str = vt_char_str, .length = sizeof (vt_char_str), };
  if (cinit_unquote_str (&$1, &dst) > 1)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_READ_CHAR, vt_char_str);
      YYERROR;
    }

  $$.vt_char = vt_char_str[0];
  $$.value_type = MR_VT_CHAR;
}
| TOK_CINIT_ID {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  $$.value_type = MR_VT_SUBSTR;
  $$.vt_substr.str = &scanner_ctx->load->str[$1.str - scanner_ctx->buf];
  $$.vt_substr.length = $1.length;
}

compaund: TOK_CINIT_LBRACE list TOK_CINIT_RBRACE

list: | list_element | list_element TOK_CINIT_COMMA list

list_element: cinit
| TOK_CINIT_DOT TOK_CINIT_ID TOK_CINIT_ASSIGN cinit {
  mr_scanner_context_t * scanner_ctx = MR_SCANNER_CONTEXT;
  mr_idx_t idx = mr_last_child_for_parent (&scanner_ctx->load->ptrs, scanner_ctx->parent);
  if (MR_NULL_IDX == idx)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_INTERNAL_PARSER_ERROR);
      YYERROR;
    }

  mr_td_t * tdp = scanner_ctx->load->ptrs.ra[idx].fdp ? scanner_ctx->load->ptrs.ra[idx].fdp->stype.tdp : NULL;
  char * type = tdp ? tdp->type.str : NULL;
  $2.str[$2.length] = 0;
  scanner_ctx->load->ptrs.ra[idx].fdp = mr_get_any_fd_by_name ($2.str, type);

  if (NULL == scanner_ctx->load->ptrs.ra[idx].fdp)
    {
      MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNKNOWN_FIELD_NAME, $2.str);
      YYERROR;
    }
}

%%

MR_LOAD_FUNC (cinit);
