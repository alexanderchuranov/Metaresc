#include <stdarg.h>
#include <pthread.h>
#include <check.h>
#include <metaresc.h>
#include <regression.h>

/*
  Loads and saves in several threads. The library used to build tables of
  escapes, of message texts and its type tables on first use without
  synchronization; ThreadSanitizer reported data races on them.
*/

TYPEDEF_ENUM (thread_color_t, THREAD_RED, THREAD_GREEN, (THREAD_BLUE, = 4));
TYPEDEF_STRUCT (thread_data_t, (thread_color_t, color), (char *, text), double value, (int32_t, bits));

#define THREADS (4)
#define ITERATIONS (20)
#define TEXT "a\tb\\c\"d<&>"

static char *
format_message (mr_message_id_t message_id, ...)
{
  va_list args;
  va_start (args, message_id);
  char * message = mr_message_format (message_id, args);
  va_end (args);
  return (message);
}

#define CHECK_LOADED(METHOD, X) (((X).color == THREAD_GREEN) && ((X).text != NULL) && (0 == strcmp ((X).text, TEXT)) \
                                 && ((X).value == 1.5) && ((X).bits == 6))

#define ROUND_TRIP(METHOD, X) ({                                        \
      bool ok = false;                                                  \
      char * saved = MR_SAVE_ ## METHOD (thread_data_t, &X);            \
      if (saved)                                                        \
        {                                                               \
          thread_data_t y;                                              \
          memset (&y, 0, sizeof (y));                                   \
          ok = (MR_SUCCESS == MR_LOAD_ ## METHOD (thread_data_t, saved, &y)) && CHECK_LOADED (METHOD, y); \
          MR_FREE_RECURSIVELY (thread_data_t, &y);                      \
          MR_FREE (saved);                                              \
        }                                                               \
      ok;                                                               \
    })

static void *
worker (void * arg)
{
  /* a pointer is wider than long on 64 bit Windows */
  intptr_t failures = 0;
  int i;
  for (i = 0; i < ITERATIONS; ++i)
    {
      char cinit[] = "{ .color = THREAD_GREEN, .text = \"a\\tb\\\\c\\\"d<&>\", .value = 1.5, .bits = 2 | 4 }";
      thread_data_t x;
      memset (&x, 0, sizeof (x));
      if ((MR_SUCCESS != MR_LOAD_CINIT (thread_data_t, cinit, &x)) || !CHECK_LOADED (CINIT, x))
        ++failures;
      failures += !ROUND_TRIP (JSON, x);
      failures += !ROUND_TRIP (SCM, x);
      failures += !ROUND_TRIP (XML1, x);
#ifdef HAVE_LIBYAML
      failures += !ROUND_TRIP (YAML, x);
#endif /* HAVE_LIBYAML */
      MR_FREE_RECURSIVELY (thread_data_t, &x);

      char * message = format_message (MR_MESSAGE_OUT_OF_MEMORY);
      if ((NULL == message) || (0 == strcmp (message, "Unknown MR_MESSAGE_ID.")))
        ++failures;
      MR_FREE (message);
    }
  return ((void*)failures);
}

START_TEST (concurrent_load_save) {
  pthread_t threads[THREADS];
  int i;
  /* the first calls initialize the library in all threads at the same time */
  for (i = 0; i < THREADS; ++i)
    ck_assert_msg (0 == pthread_create (&threads[i], NULL, worker, NULL), "pthread_create failed");
  for (i = 0; i < THREADS; ++i)
    {
      void * failures = NULL;
      ck_assert_msg (0 == pthread_join (threads[i], &failures), "pthread_join failed");
      ck_assert_msg (NULL == failures, "thread %d had %" PRIdPTR " failures", i, (intptr_t)failures);
    }
} END_TEST

MAIN_TEST_SUITE ((concurrent_load_save, "loads and saves in several threads"));
