/* -*- C -*- */
/* I hate this bloody country. Smash. */
/* This file is a part of Metaresc project */

#ifndef _LEXER_H_
#define _LEXER_H_

#include <metaresc.h>
#include <mr_load.h>

TYPEDEF_STRUCT (mr_token_lloc_t, ATTRIBUTES ( , "token location"),
                (mr_lloc_t, start, , "start of the token"),
                (mr_lloc_t, end, , "end of the token"),
                );

#define MR_PARSE_ERROR(LLOCP, SCANNER, ERROR_MSG)			\
  MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_PARSE_ERROR, ERROR_MSG,		\
              (LLOCP)->start.lineno, (LLOCP)->start.column, (LLOCP)->end.lineno, (LLOCP)->end.column)

/**
 * Advances the location of the lexer (line, column and offset) up to a
 * position in the parsed text.
 * @param scanner_ctx context of the scanner
 * @param ptr position in the parsed text
 */
static inline void mr_calc_lloc (mr_scanner_context_t * scanner_ctx, char * ptr)
{
  for ( ; &scanner_ctx->buf[scanner_ctx->lloc.offset] < ptr; ++scanner_ctx->lloc.offset)
    if ('\n' == scanner_ctx->buf[scanner_ctx->lloc.offset])
      {
        ++scanner_ctx->lloc.lineno;
        scanner_ctx->lloc.column = 0;
      }
    else
      ++scanner_ctx->lloc.column;
}

/**
 * Compares a string with a substring.
 * @param str zero terminated string
 * @param substr substring
 * @return 0 if equal, nonzero otherwise
 */
static inline int mr_substrcmp (char * str, mr_substr_t * substr)
{
  typeof (substr->length) str_len = strlen (str);
  /* a difference of the lengths may not fit an int, and 2^32 would be truncated to 0 */
  if (str_len != substr->length)
    return ((str_len < substr->length) ? -1 : 1);
  return (strncmp (str, substr->str, str_len));
}

/**
 * Finds an identifier in a text, skipping leading whitespaces.
 * @param substr receives the identifier
 * @param start text
 */
static inline void mr_get_id (mr_substr_t * substr, char * start)
{
  char * stop;
  while (isspace (*start))
    ++start;
  stop = start;
  while (isalnum (*stop) || ('_' == *stop))
    ++stop;
  substr->str = start;
  substr->length = stop - start;
}

#define YY_USER_ACTION ({				\
      mr_scanner_context_t * scanner_ctx = yyextra;	\
      mr_calc_lloc (scanner_ctx, yy_bp);		\
      yylloc->start = scanner_ctx->lloc;		\
      mr_calc_lloc (scanner_ctx, yy_cp);		\
      yylloc->end = scanner_ctx->lloc;			\
    });

#define YYLLOC_DEFAULT(Current, Rhs, N)					\
  ({									\
    if (N)								\
      {									\
        (Current).start.lineno = YYRHSLOC (Rhs, 1).start.lineno;        \
        (Current).start.column = YYRHSLOC (Rhs, 1).start.column;        \
        (Current).start.offset = YYRHSLOC (Rhs, 1).start.offset;        \
        (Current).end.lineno = YYRHSLOC (Rhs, N).end.lineno;		\
        (Current).end.column = YYRHSLOC (Rhs, N).end.column;		\
        (Current).end.offset = YYRHSLOC (Rhs, N).end.offset;		\
      }									\
    else                                                                \
      {									\
        (Current).start.lineno = (Current).end.lineno = YYRHSLOC (Rhs, 0).end.lineno; \
        (Current).start.column = (Current).end.column = YYRHSLOC (Rhs, 0).end.column; \
        (Current).start.offset = (Current).end.offset = YYRHSLOC (Rhs, 0).end.offset; \
      }									\
  })

/*
  Returns all but the first N characters of a token to the input. It is yyless
  of flex, which keeps N in an int and so moves the scanner out of the text if
  a token is longer than 2 GiB. It is used in actions of a lexer.
*/
#define MR_YYLESS(N) ({				\
      *yy_cp = yyg->yy_hold_char;			\
      yyg->yy_c_buf_p = yy_cp = yy_bp + (N);		\
      YY_DO_BEFORE_ACTION;				\
    })

#define YY_NO_INPUT
#define YYINITDEPTH 256
#define YYMAXDEPTH ((unsigned)-1)

/*
  Defines mr_status_t mr_<METHOD>_load (char * str, mr_load_t * load)
  that parses a text with the flex/bison parser of METHOD into node descriptors.
  On failure the parsed values are freed. It returns MR_SUCCESS or MR_FAILURE.

  The functions of flex that scan a string keep its length in an int. So the
  scanner gets an empty buffer at the end of the text, and the first call of the
  lexer starts from the position of the buffer, moved to the beginning of the
  text. Such a buffer is never refilled, flex only needs to know where it ends.
*/
#define MR_LOAD_FUNC(METHOD)                                                                  \
  mr_status_t mr_ ## METHOD ## _load (char * str, mr_load_t * load) {                         \
    mr_status_t status = MR_FAILURE;                                                          \
    yyscan_t scanner;                                                                         \
    mr_scanner_context_t scanner_ctx = { .lloc.lineno = 1, .load = load };                    \
    if (NULL == str)                                                                          \
      {                                                                                       \
        MR_MESSAGE (MR_LL_ERROR, MR_MESSAGE_UNEXPECTED_NULL_POINTER);                         \
        return (MR_FAILURE);                                                                  \
      }                                                                                       \
    if (mr_ ## METHOD ## _lex_init_extra (&scanner_ctx, &scanner))                            \
      {                                                                                       \
        MR_MESSAGE (MR_LL_FATAL, MR_MESSAGE_OUT_OF_MEMORY);                                   \
        return (MR_FAILURE);                                                                  \
      }                                                                                       \
    /* the lexer and the parser write into the text, so they get a copy with two zeros at the end */ \
    size_t length = strlen (str);                                                             \
    char * text = mr_ ## METHOD ## _alloc (length + 2, scanner);                              \
    if (NULL == text)                                                                         \
      MR_MESSAGE (MR_LL_FATAL, MR_MESSAGE_OUT_OF_MEMORY);                                     \
    else                                                                                      \
      {                                                                                       \
        load->str = str;                                                                      \
        memcpy (text, str, length);                                                           \
        text[length] = text[length + 1] = 0;                                                  \
        scanner_ctx.buf = text;                                                               \
        YY_BUFFER_STATE buffer = mr_ ## METHOD ## __scan_buffer (&text[length], 2, scanner);  \
        if (NULL == buffer)                                                                   \
          MR_MESSAGE (MR_LL_FATAL, MR_MESSAGE_OUT_OF_MEMORY);                                 \
        else                                                                                  \
          {                                                                                   \
            buffer->yy_buf_pos = text;                                                        \
            if (0 == mr_ ## METHOD ## _parse (scanner))                                       \
              status = MR_SUCCESS;                                                            \
          }                                                                                   \
      }                                                                                       \
    if (status != MR_SUCCESS)                                                                 \
      mr_free_load_values (&load->ptrs);                                                      \
    mr_ ## METHOD ## _free (text, scanner);                                                   \
    mr_ ## METHOD ## _lex_destroy (scanner);                                                  \
    return (status);                                                                          \
  }

#endif /* _LEXER_H_ */
