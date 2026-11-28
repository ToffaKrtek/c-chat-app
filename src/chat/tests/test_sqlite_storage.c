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
static char* tmpfile_path;

static void setup(void) {
  // Create a temporary file for SQLite
  tmpfile_path = strdup("/tmp/test_chat_sqlite_XXXXXX");
  int fd = mkstemp(tmpfile_path);
  cr_assert(fd >= 0, "Failed to create temp file");
  close(fd);

  storage = chat_storage_new_sqlite(tmpfile_path);
  cr_assert(storage != NULL, "Failed to create sqlite storage");
}

static void teardown(void) {
  chat_storage_free(storage);
  storage = NULL;
  if (tmpfile_path) {
    unlink(tmpfile_path);
    free(tmpfile_path);
    tmpfile_path = NULL;
  }
}

Test(sqlite_storage, create_chat, .init = setup, .fini = teardown) {
  chat_t* chat = chat_create(storage, "test_chat");
  cr_assert(chat != NULL);
  cr_assert(strcmp(chat->name, "test_chat") == 0);
  cr_assert(chat->id == 1);
}

Test(sqlite_storage, create_multiple_chats, .init = setup, .fini = teardown) {
  chat_t* chat1 = chat_create(storage, "chat_one");
  chat_t* chat2 = chat_create(storage, "chat_two");
  cr_assert(chat1 != NULL);
  cr_assert(chat2 != NULL);
  cr_assert(chat1->id == 1);
  cr_assert(chat2->id == 2);
  cr_assert(strcmp(chat1->name, "chat_one") == 0);
  cr_assert(strcmp(chat2->name, "chat_two") == 0);
}

Test(sqlite_storage, get_chat, .init = setup, .fini = teardown) {
  chat_create(storage, "test_chat");
  chat_t* chat = chat_get(storage, 1);
  cr_assert(chat != NULL);
  cr_assert(strcmp(chat->name, "test_chat") == 0);
  cr_assert(chat->id == 1);
  cr_assert(chat->message_count == 0);
}

Test(sqlite_storage, get_chat_not_found, .init = setup, .fini = teardown) {
  chat_t* chat = chat_get(storage, 999);
  cr_assert(chat == NULL);
}

Test(sqlite_storage, get_all_chats, .init = setup, .fini = teardown) {
  chat_create(storage, "chat_a");
  chat_create(storage, "chat_b");
  chat_create(storage, "chat_c");

  chat_t chats[CHAT_MAX_CHATS];
  uint32_t count = CHAT_MAX_CHATS;
  int res = chat_get_all(storage, chats, &count);
  cr_assert(res == EXIT_SUCCESS);
  cr_assert(count == 3);
  cr_assert(strcmp(chats[0].name, "chat_a") == 0);
  cr_assert(strcmp(chats[1].name, "chat_b") == 0);
  cr_assert(strcmp(chats[2].name, "chat_c") == 0);
}

Test(sqlite_storage, delete_chat, .init = setup, .fini = teardown) {
  chat_create(storage, "to_delete");
  int res = chat_delete(storage, 1);
  cr_assert(res == EXIT_SUCCESS);

  chat_t* chat = chat_get(storage, 1);
  cr_assert(chat == NULL);
}

Test(sqlite_storage, delete_chat_not_found, .init = setup, .fini = teardown) {
  int res = chat_delete(storage, 999);
  cr_assert(res != EXIT_SUCCESS);
}

Test(sqlite_storage, create_message, .init = setup, .fini = teardown) {
  chat_t* chat = chat_create(storage, "test");
  chat_message_t* msg = chat_create_message(storage, true, chat->id, "hello");
  cr_assert(msg != NULL);
  cr_assert(strcmp(msg->text, "hello") == 0);
  cr_assert(msg->id == 1);
  cr_assert(msg->is_sender == true);
  cr_assert(msg->is_read == true);
}

Test(sqlite_storage, create_incoming_message, .init = setup, .fini = teardown) {
  chat_t* chat = chat_create(storage, "test");
  chat_message_t* msg = chat_create_message(storage, false, chat->id, "world");
  cr_assert(msg != NULL);
  cr_assert(strcmp(msg->text, "world") == 0);
  cr_assert(msg->is_sender == false);
  cr_assert(msg->is_read == false);
}

Test(sqlite_storage, get_message, .init = setup, .fini = teardown) {
  chat_t* chat = chat_create(storage, "test");
  chat_create_message(storage, true, chat->id, "first message");
  chat_message_t* msg = chat_get(storage, chat->id)->messages[0];
  // Messages are not loaded from sqlite into chat->messages array yet
  // This tests the message API directly
  uint32_t len = chat_get_length(storage, chat->id);
  cr_assert(len == 1);
}

Test(sqlite_storage, message_count_after_create, .init = setup, .fini = teardown) {
  chat_t* chat = chat_create(storage, "test");
  cr_assert(chat->message_count == 0);

  chat_create_message(storage, true, chat->id, "msg1");
  chat_create_message(storage, true, chat->id, "msg2");
  chat_create_message(storage, true, chat->id, "msg3");

  uint32_t len = chat_get_length(storage, chat->id);
  cr_assert(len == 3);
}

Test(sqlite_storage, delete_message, .init = setup, .fini = teardown) {
  chat_t* chat = chat_create(storage, "test");
  chat_message_t* msg = chat_create_message(storage, true, chat->id, "delete me");
  int res = chat_delete_message(storage, chat->id, msg->id);
  cr_assert(res == EXIT_SUCCESS);

  uint32_t len = chat_get_length(storage, chat->id);
  cr_assert(len == 0);
}

Test(sqlite_storage, read_message, .init = setup, .fini = teardown) {
  chat_t* chat = chat_create(storage, "test");
  chat_create_message(storage, false, chat->id, "unread");

  bool has_unread = chat_has_unread_messages(storage, chat->id);
  cr_assert(has_unread == true);

  // Read the first message (id=1)
  int res = chat_read_message(storage, chat->id, 1);
  cr_assert(res == EXIT_SUCCESS);

  has_unread = chat_has_unread_messages(storage, chat->id);
  cr_assert(has_unread == false);
}

Test(sqlite_storage, update_message, .init = setup, .fini = teardown) {
  chat_t* chat = chat_create(storage, "test");
  chat_message_t* msg = chat_create_message(storage, false, chat->id, "original");
  cr_assert(msg != NULL);

  msg->is_read = true;
  int res = chat_update_message(storage, msg);
  cr_assert(res == EXIT_SUCCESS);

  // Verify by checking unread status
  bool has_unread = chat_has_unread_messages(storage, chat->id);
  cr_assert(has_unread == false);
}

Test(sqlite_storage, long_text, .init = setup, .fini = teardown) {
  chat_t* chat = chat_create(storage, "test");
  char long_text[CHAT_MAX_TEXT_LENGTH];
  memset(long_text, 'A', CHAT_MAX_TEXT_LENGTH - 1);
  long_text[CHAT_MAX_TEXT_LENGTH - 1] = '\0';

  chat_message_t* msg = chat_create_message(storage, true, chat->id, long_text);
  cr_assert(msg != NULL);
  cr_assert(strcmp(msg->text, long_text) == 0);
}

Test(sqlite_storage, persistence, .init = setup, .fini = teardown) {
  // Create data in first storage
  chat_t* chat = chat_create(storage, "persistent_chat");
  chat_create_message(storage, true, chat->id, "persistent_message");

  // Close storage
  chat_storage_free(storage);
  storage = NULL;

  // Reopen storage from same file
  storage = chat_storage_new_sqlite(tmpfile_path);
  cr_assert(storage != NULL);

  // Verify data persists
  chat_t* loaded_chat = chat_get(storage, 1);
  cr_assert(loaded_chat != NULL);
  cr_assert(strcmp(loaded_chat->name, "persistent_chat") == 0);

  uint32_t len = chat_get_length(storage, 1);
  cr_assert(len == 1);
}

Test(sqlite_storage, chat_with_long_name, .init = setup, .fini = teardown) {
  char long_name[CHAT_MAX_NAME_LENGTH];
  memset(long_name, 'X', CHAT_MAX_NAME_LENGTH - 1);
  long_name[CHAT_MAX_NAME_LENGTH - 1] = '\0';

  chat_t* chat = chat_create(storage, long_name);
  cr_assert(chat != NULL);
  cr_assert(strcmp(chat->name, long_name) == 0);

  // Verify after reload
  chat_storage_free(storage);
  storage = chat_storage_new_sqlite(tmpfile_path);
  cr_assert(storage != NULL);

  chat_t* loaded = chat_get(storage, 1);
  cr_assert(loaded != NULL);
  cr_assert(strcmp(loaded->name, long_name) == 0);
}
