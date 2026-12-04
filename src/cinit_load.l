/* -*- C -*- */
/* I hate this bloody country. Smash. */
/* This file is a part of Metaresc project */

%option 8bit reentrant bison-bridge bison-locations
%option warn nounput never-interactive noyywrap
%option extra-type="mr_scanner_context_t*"
%option prefix="mr_cinit_"
%{
#include <string.h>
#include <complex.h>
#include <math.h>
#include <ctype.h>

#include <metaresc.h>
#include <lexer.h>
#define MR_CINIT_LTYPE mr_token_lloc_t
#include <cinit_load.tab.h>
#define YYSTYPE MR_CINIT_STYPE
#define YYLTYPE MR_CINIT_LTYPE

   static void
   get_type (mr_substr_t * substr, char * start)
   {
     while (isspace (*start))
       ++start;

     substr->str = start;
     substr->length = strlen (start);

     char * stop = memchr (substr->str, ')', substr->length);
     if (stop)
       {
	 while (--stop > start)
	   if (!((isspace (*stop) || ('[' == *stop) || (']' == *stop) || ('*' == *stop))))
	     break;
	 substr->length = stop - start + 1;
       }
   }

%}

%x in_comment
 /* a name of a field follows a dot, so it is not a keyword or a number (I, inf, NULL, true) */
%x field_name

WS        [[:space:]]*
ID        [_[:alpha:]][_[:alnum:]]*
INT_NUMBER [[:digit:]]+
HEX_NUMBER (0x|0X)[[:xdigit:]]+
OCT_NUMBER 0[[0-7]]+
NUMBER {INT_NUMBER}|{HEX_NUMBER}|{OCT_NUMBER}
FLOAT_NAN [+-]?[Nn][Aa][Nn]
FLOAT_INF [+-]?[Ii][Nn][Ff]
FLOAT_NUMBER {FLOAT_NAN}|{FLOAT_INF}|{INT_NUMBER}("."[[:digit:]]*)?([eE][+-]?{INT_NUMBER})?
IMAGENARY_NUMBER {INT_NUMBER}("."[[:digit:]]*)?([eE][+-]?{INT_NUMBER})?[Ii]
%%

{WS}  { /* eat up whitespace */ }

"NULL" { return (TOK_CINIT_NULL); }
"false" { yylval->value.value_type = MR_VT_INTMAX; yylval->value.vt_intmax = false; return (TOK_CINIT_NUMBER); }
"FALSE" { yylval->value.value_type = MR_VT_INTMAX; yylval->value.vt_intmax = false; return (TOK_CINIT_NUMBER); }
"true" { yylval->value.value_type = MR_VT_INTMAX; yylval->value.vt_intmax = true; return (TOK_CINIT_NUMBER); }
"TRUE" { yylval->value.value_type = MR_VT_INTMAX; yylval->value.vt_intmax = true; return (TOK_CINIT_NUMBER); }
[Ii] { yylval->value.value_type = MR_VT_COMPLEX_LONG_DOUBLE; yylval->value.vt_complex_long_double = I; return (TOK_CINIT_NUMBER); }

{NUMBER} { mr_value_set_int_literal (&yylval->value, yytext, 0); return (TOK_CINIT_NUMBER); }

{FLOAT_NUMBER} { yylval->value.value_type = MR_VT_LONG_DOUBLE; yylval->value.vt_long_double = strtold (yytext, NULL); return (TOK_CINIT_NUMBER); }

{IMAGENARY_NUMBER} {
  yylval->value.value_type = MR_VT_COMPLEX_LONG_DOUBLE;
  yylval->value.vt_complex_long_double = I * strtold (yytext, NULL);
  return (TOK_CINIT_NUMBER);
}

{ID} {
  yylval->string.str = yytext;
  yylval->string.length = strlen (yytext);
  return (TOK_CINIT_ID);
}

"\""([^\"\\]|\\.)*"\"" {
  yylval->string.str = &yytext[1];
  yylval->string.length = strlen (yytext) - 2 * sizeof (yytext[0]);
  return (TOK_CINIT_STRING);
}

"\'"([^\'\\]|\\.)*"\'" {
  yylval->string.str = &yytext[1];
  yylval->string.length = strlen (yytext) - 2 * sizeof (yytext[0]);
  return (TOK_CINIT_CHAR);
}

"("{WS}({ID}{WS})*{ID}{WS}\*?{WS}("["{WS}"]")?{WS}")" { get_type (&yylval->string, &yytext[1]); return (TOK_CINIT_FIELD_CAST); }

"/*"{WS}{ID}{WS}"="{WS}[[:digit:]]+{WS}"*/" {
  mr_get_id (&yylval->id_ivalue.id, &yytext[2]);
  if (MR_SUCCESS != mr_parse_idx (strchr (yytext, '=') + 1, NULL, &yylval->id_ivalue.ivalue))
    return (TOK_CINIT_ERROR);
  return (TOK_CINIT_ID_IVALUE);
				       }

"/*" { BEGIN(in_comment); }
<in_comment>[^*\n]*        /* eat anything that's not a '*' */
<in_comment>"*"+[^*/\n]*   /* eat up '*'s not followed by '/'s */
<in_comment>\n
<in_comment>"*"+"/" { BEGIN(INITIAL); }

"+"       { return (TOK_CINIT_PLUS); }
"-"       { return (TOK_CINIT_MINUS); }
"*"       { return (TOK_CINIT_MUL); }
"/"       { return (TOK_CINIT_DIV); }
"%"       { return (TOK_CINIT_MOD); }
"|"       { return (TOK_CINIT_BIT_OR); }
"&"       { return (TOK_CINIT_BIT_AND); }
"^"       { return (TOK_CINIT_BIT_XOR); }

"{"       { return (TOK_CINIT_LBRACE); }
"}"       { return (TOK_CINIT_RBRACE); }
"("       { return (TOK_CINIT_LPAREN); }
")"       { return (TOK_CINIT_RPAREN); }
","       { return (TOK_CINIT_COMMA); }
"."       { BEGIN(field_name); return (TOK_CINIT_DOT); }

<field_name>{WS} { /* eat up whitespace */ }
<field_name>{ID} {
  BEGIN(INITIAL);
  yylval->string.str = yytext;
  yylval->string.length = strlen (yytext);
  return (TOK_CINIT_ID);
}
<field_name>.|\n { yyless (0); BEGIN(INITIAL); }
"="       { return (TOK_CINIT_ASSIGN); }
.         { return (TOK_CINIT_ERROR); }
%%
