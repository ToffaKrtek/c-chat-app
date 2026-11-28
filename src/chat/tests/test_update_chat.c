#include <assert.h>
#include <criterion/criterion.h>
#include <criterion/internal/test.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "chat/chat_module.h"
#include "chat/chat_storage.h"

static chat_storage_t* storage;

static void setup(void) { storage = chat_storage_new_memory(); }
static void teardown(void) { chat_storage_free(storage); }

Test(update_chat_api, update_chat_name, .init = setup, .fini = teardown) {
  chat_t* chat = chat_create(storage, "old_name");
  cr_assert(chat != NULL);
  cr_assert(strcmp(chat->name, "old_name") == 0);

  snprintf(chat->name, CHAT_MAX_NAME_LENGTH, "new_name");
  int res = chat_update(storage, chat);
  cr_assert(res == EXIT_SUCCESS);

  chat_t* updated = chat_get(storage, chat->id);
  cr_assert(updated != NULL);
  cr_assert(strcmp(updated->name, "new_name") == 0);
}

Test(update_chat_api, update_chat_not_found, .init = setup, .fini = teardown) {
  chat_t chat;
  chat.id = 999;
  snprintf(chat.name, CHAT_MAX_NAME_LENGTH, "nonexistent");

  int res = chat_update(storage, &chat);
  cr_assert(res != EXIT_SUCCESS);
}

Test(update_chat_api, update_chat_preserves_messages, .init = setup, .fini = teardown) {
  chat_t* chat = chat_create(storage, "test");
  chat_create_message(storage, true, chat->id, "msg1");
  chat_create_message(storage, true, chat->id, "msg2");

  uint32_t msg_count = chat_get_length(storage, chat->id);
  cr_assert(msg_count == 2);

  snprintf(chat->name, CHAT_MAX_NAME_LENGTH, "renamed");
  int res = chat_update(storage, chat);
  cr_assert(res == EXIT_SUCCESS);

  chat_t* updated = chat_get(storage, chat->id);
  cr_assert(strcmp(updated->name, "renamed") == 0);
  cr_assert(chat_get_length(storage, chat->id) == 2);
}

/* ========== SQLite tests ========== */

static chat_storage_t* sqlite_storage;
static char* sqlite_tmpfile;

static void sqlite_setup(void) {
  sqlite_tmpfile = strdup("/tmp/test_update_sqlite_XXXXXX");
  int fd = mkstemp(sqlite_tmpfile);
  cr_assert(fd >= 0);
  close(fd);
  sqlite_storage = chat_storage_new_sqlite(sqlite_tmpfile);
  cr_assert(sqlite_storage != NULL);
}

static void sqlite_teardown(void) {
  chat_storage_free(sqlite_storage);
  sqlite_storage = NULL;
  if (sqlite_tmpfile) {
    unlink(sqlite_tmpfile);
    free(sqlite_tmpfile);
    sqlite_tmpfile = NULL;
  }
}

Test(update_chat_sqlite, update_chat_name, .init = sqlite_setup, .fini = sqlite_teardown) {
  chat_t* chat = chat_create(sqlite_storage, "old_name");
  cr_assert(chat != NULL);

  snprintf(chat->name, CHAT_MAX_NAME_LENGTH, "new_name");
  int res = chat_update(sqlite_storage, chat);
  cr_assert(res == EXIT_SUCCESS);

  chat_t* updated = chat_get(sqlite_storage, chat->id);
  cr_assert(updated != NULL);
  cr_assert(strcmp(updated->name, "new_name") == 0);
}

Test(update_chat_sqlite, update_chat_persistence, .init = sqlite_setup, .fini = sqlite_teardown) {
  chat_t* chat = chat_create(sqlite_storage, "original");

  snprintf(chat->name, CHAT_MAX_NAME_LENGTH, "updated");
  chat_update(sqlite_storage, chat);

  // Close and reopen
  chat_storage_free(sqlite_storage);
  sqlite_storage = chat_storage_new_sqlite(sqlite_tmpfile);

  chat_t* loaded = chat_get(sqlite_storage, 1);
  cr_assert(loaded != NULL);
  cr_assert(strcmp(loaded->name, "updated") == 0);
}
