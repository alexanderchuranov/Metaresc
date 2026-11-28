#include <stdarg.h>
#include <check.h>
#include <metaresc.h>
#include <regression.h>

/* mr_message_format and mr_message are public: identifiers and levels come from the caller */

static char *
format_message (mr_message_id_t message_id, ...)
{
  va_list args;
  va_start (args, message_id);
  char * message = mr_message_format (message_id, args);
  va_end (args);
  return (message);
}

START_TEST (message_out_of_range) {
  char * message = format_message (MR_MESSAGE_OUT_OF_MEMORY);
  ck_assert_msg ((message != NULL) && (strlen (message) > 0), "a known message is not formatted");
  MR_FREE (message);

  message = format_message ((mr_message_id_t)(MR_MESSAGE_LAST + 1));
  ck_assert_msg ((message != NULL) && (0 == strcmp (message, "Unknown MR_MESSAGE_ID.")),
                 "an unknown message is formatted as '%s'", message ? message : "NULL");
  MR_FREE (message);

  /* a log level after the last one is printed as Unknown */
  mr_message (__FILE__, __func__, __LINE__, (mr_log_level_t)(MR_LL_OFF + 1), MR_MESSAGE_OUT_OF_MEMORY);
} END_TEST

MAIN_TEST_SUITE ((message_out_of_range, "message identifiers and log levels out of range are not read past the tables"));
