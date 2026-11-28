#include <assert.h>
#include <criterion/criterion.h>
#include <criterion/internal/test.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chat/chat_module.h"
#include "chat/chat_storage.h"

static chat_storage_t *storage;

static void setup(void) { storage = chat_storage_new_memory(); }
static void teardown(void) { chat_storage_free(storage); }

Test(chat_api, create_chat, .init = setup, .fini = teardown) {
  chat_t *chat = chat_create(storage, "test");
  cr_assert(chat != NULL);
  cr_assert(strcmp(chat->name, "test") == 0);
  cr_assert(chat->id != 0);
}

Test(chat_api, delete_chat_error, .init = setup, .fini = teardown) {
  bool res = chat_delete(storage, 999);
  cr_assert(res != EXIT_SUCCESS);
}

Test(chat_api, delete_chat, .init = setup, .fini = teardown) {
  chat_t *chat = chat_create(storage, "test");
  bool res = chat_delete(storage, chat->id);
  cr_assert(res == EXIT_SUCCESS);
}

Test(chat_api, get_chat_error, .init = setup, .fini = teardown) {
  chat_t *chat = chat_get(storage, 999);
  cr_assert(chat == NULL);
}

Test(chat_api, chat_get_length_zero_on_error, .init = setup, .fini = teardown) {
  uint32_t res = chat_get_length(storage, 999);
  cr_assert(res == 0);
}

Test(chat_api, chat_has_unread_messages_empty, .init = setup,
     .fini = teardown) {
  chat_t *chat = chat_create(storage, "test");
  bool res = chat_has_unread_messages(storage, chat->id);
  cr_assert(res == false);
}

Test(chat_api, chat_has_unread_messages, .init = setup, .fini = teardown) {
  chat_t *chat = chat_create(storage, "test");
  chat_message_t *message =
      chat_create_message(storage, false, chat->id, "test");
  bool res = chat_has_unread_messages(storage, chat->id);
  cr_assert(res == true);
}

Test(chat_api, chat_has_unread_messages_no_empty_false, .init = setup,
     .fini = teardown) {
  chat_t *chat = chat_create(storage, "test");
  chat_message_t *message =
      chat_create_message(storage, true, chat->id, "test");
  bool res = chat_has_unread_messages(storage, chat->id);
  cr_assert(res == false);
}

Test(chat_api, chat_get_length_no_zero, .init = setup, .fini = teardown) {
  chat_t *chat = chat_create(storage, "test");
  chat_message_t *message =
      chat_create_message(storage, true, chat->id, "test");
  uint32_t res = chat_get_length(storage, chat->id);
  cr_assert(res == 1);
}

Test(chat_api, chat_get_all_zero, .init = setup, .fini = teardown) {
  chat_t chats[CHAT_MAX_CHATS];
  uint32_t count = CHAT_MAX_CHATS;
  int res = chat_get_all(storage, chats, &count);
  cr_assert(res == EXIT_SUCCESS);
  cr_assert(count == 0);
}

Test(chat_api, chat_get_all, .init = setup, .fini = teardown) {
  chat_t *chat = chat_create(storage, "test");
  chat_t chats[CHAT_MAX_CHATS];
  uint32_t count = CHAT_MAX_CHATS;
  int res = chat_get_all(storage, chats, &count);
  cr_assert(res == EXIT_SUCCESS);
  cr_assert(count == 1);
}

Test(chat_api, chat_get_all_error, .init = setup, .fini = teardown) {
  chat_t *chat = chat_create(storage, "test");
}

Test(chat_api, chat_get_all_with_messages, .init = setup, .fini = teardown) {
  chat_t *chat = chat_create(storage, "test_chat");
  chat_create_message(storage, true, chat->id, "hello");
  chat_create_message(storage, false, chat->id, "world");

  chat_t chats[CHAT_MAX_CHATS];
  uint32_t count = CHAT_MAX_CHATS;
  int res = chat_get_all(storage, chats, &count);
  cr_assert(res == EXIT_SUCCESS);
  cr_assert(count == 1);

  // Verify messages are deep-copied
  cr_assert(chats[0].message_count == 2);
  cr_assert(chats[0].messages[0] != NULL);
  cr_assert(chats[0].messages[1] != NULL);
  cr_assert(strcmp(chats[0].messages[0]->text, "hello") == 0);
  cr_assert(strcmp(chats[0].messages[1]->text, "world") == 0);
  cr_assert(chats[0].messages[0]->is_sender == true);
  cr_assert(chats[0].messages[1]->is_sender == false);
}

Test(chat_api, chat_get_all_deep_copy_independent, .init = setup, .fini = teardown) {
  chat_t *chat = chat_create(storage, "test_chat");
  chat_create_message(storage, true, chat->id, "original");

  chat_t chats[CHAT_MAX_CHATS];
  uint32_t count = CHAT_MAX_CHATS;
  chat_get_all(storage, chats, &count);

  // Modify the copy — should not affect original
  if (chats[0].message_count > 0 && chats[0].messages[0]) {
    snprintf(chats[0].messages[0]->text, sizeof(chats[0].messages[0]->text), "modified");
  }

  // Get original again and verify it's unchanged
  chat_t retrieved[CHAT_MAX_CHATS];
  uint32_t count2 = CHAT_MAX_CHATS;
  chat_get_all(storage, retrieved, &count2);
  cr_assert(strcmp(retrieved[0].messages[0]->text, "original") == 0);
}
