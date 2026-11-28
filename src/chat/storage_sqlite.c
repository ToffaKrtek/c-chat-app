#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chat_module.h"
#include "chat_storage.h"

typedef struct {
  sqlite3* db;
} sqlite_backend_t;

// HELPERS
static char* duplicate_string(const char* str) {
  if (!str) return NULL;
  size_t len = strlen(str);
  char* dst = malloc(len + 1);
  if (dst) {
    memcpy(dst, str, len + 1);
  }
  return dst;
}

static void copy_string_safe(char* dst, size_t dst_size, const char* src) {
  if (!dst || !src) return;
  snprintf(dst, dst_size, "%s", src);
}
// HELPERS
//
// CORE
static bool sqlite_open(chat_storage_t* self, const char* url) {
  sqlite_backend_t* backend = (sqlite_backend_t*)self->backend_data;
  int rc = sqlite3_open(url, &backend->db);
  if (rc != SQLITE_OK) {
    sqlite3_close(backend->db);
    backend->db = NULL;
    return false;
  }
  const char* create_chat_sql =
      "CREATE TABLE IF NOT EXISTS chats ("
      "id INTEGER PRIMARY KEY,"
      "name TEXT"
      ");";
  const char* create_message_sql =
      "CREATE TABLE IF NOT EXISTS messages ("
      "id INTEGER PRIMARY KEY,"
      "chat_id INTEGER,"
      "is_sender INTEGER,"
      "is_read INTEGER,"
      "content TEXT"
      ");";
  char* errmsg = NULL;
  rc = sqlite3_exec(backend->db, create_chat_sql, NULL, NULL, &errmsg);
  if (rc != SQLITE_OK) {
    sqlite3_free(errmsg);
    sqlite3_close(backend->db);
    backend->db = NULL;
    return false;
  }
  rc = sqlite3_exec(backend->db, create_message_sql, NULL, NULL, &errmsg);
  if (rc != SQLITE_OK) {
    sqlite3_free(errmsg);
    sqlite3_close(backend->db);
    backend->db = NULL;
    return false;
  }
  return true;
}

static void sqlite_free_chat(chat_t* chat) {
  if (!chat) return;
  for (uint32_t i = 0; i < chat->message_count; i++) {
    free(chat->messages[i]);
  }
  free(chat);
}

static void sqlite_close(chat_storage_t* self) {
  sqlite_backend_t* backend = (sqlite_backend_t*)self->backend_data;
  if (backend) {
    if (backend->db) {
      sqlite3_close(backend->db);
      backend->db = NULL;
    }
    free(backend);
    self->backend_data = NULL;
  }
}
// CORE
// MESSAGE
static bool sqlite_create_message(chat_storage_t* self,
                                  const chat_message_t* message) {
  sqlite_backend_t* backend = (sqlite_backend_t*)self->backend_data;
  const char* sql =
      "INSERT INTO messages (id, chat_id, is_sender, is_read, content) VALUES "
      "(?, ?, ?, ?, ?);";
  sqlite3_stmt* stmt;
  int rc = sqlite3_prepare_v2(backend->db, sql, -1, &stmt, NULL);
  if (rc != SQLITE_OK) return false;
  sqlite3_bind_int(stmt, 1, message->id);
  sqlite3_bind_int(stmt, 2, message->chat_id);
  sqlite3_bind_int(stmt, 3, message->is_sender ? 1 : 0);
  sqlite3_bind_int(stmt, 4, message->is_read ? 1 : 0);
  sqlite3_bind_text(stmt, 5, message->text, -1, SQLITE_STATIC);
  rc = sqlite3_step(stmt);
  sqlite3_finalize(stmt);
  return rc == SQLITE_DONE;
}

static chat_message_t* sqlite_get_message(chat_storage_t* self,
                                          uint32_t chat_id, uint32_t id) {
  sqlite_backend_t* backend = (sqlite_backend_t*)self->backend_data;
  const char* sql = "SELECT * FROM messages WHERE chat_id = ? AND id = ?;";
  sqlite3_stmt* stmt;
  int rc = sqlite3_prepare_v2(backend->db, sql, -1, &stmt, NULL);
  if (rc != SQLITE_OK) return NULL;
  sqlite3_bind_int(stmt, 1, chat_id);
  sqlite3_bind_int(stmt, 2, id);
  chat_message_t* message = NULL;
  if (sqlite3_step(stmt) == SQLITE_ROW) {
    message = malloc(sizeof(chat_message_t));
    if (message) {
      message->id = sqlite3_column_int(stmt, 0);
      message->chat_id = sqlite3_column_int(stmt, 1);
      message->is_sender = sqlite3_column_int(stmt, 2) == 1 ? true : false;
      message->is_read = sqlite3_column_int(stmt, 3) == 1 ? true : false;
      const unsigned char* content = sqlite3_column_text(stmt, 4);
      copy_string_safe(message->text, sizeof(message->text),
                       (const char*)content);
    }
  }
  sqlite3_finalize(stmt);
  return message;
}

static bool sqlite_get_messages(chat_storage_t* self, uint32_t chat_id,
                                chat_message_t* out, uint32_t* count) {
  sqlite_backend_t* backend = (sqlite_backend_t*)self->backend_data;
  const char* sql =
      "SELECT * FROM messages WHERE chat_id = ? ORDER BY id LIMIT ?;";
  sqlite3_stmt* stmt;
  int rc = sqlite3_prepare_v2(backend->db, sql, -1, &stmt, NULL);
  if (rc != SQLITE_OK) return NULL;
  sqlite3_bind_int(stmt, 1, chat_id);
  sqlite3_bind_int(stmt, 2, *count);
  uint32_t idx = 0;
  while (idx < *count && sqlite3_step(stmt) == SQLITE_ROW) {
    out[idx].id = sqlite3_column_int(stmt, 0);
    out[idx].chat_id = sqlite3_column_int(stmt, 1);
    out[idx].is_sender = sqlite3_column_int(stmt, 2) == 1 ? true : false;
    out[idx].is_read = sqlite3_column_int(stmt, 3) == 1 ? true : false;
    const unsigned char* content = sqlite3_column_text(stmt, 4);
    copy_string_safe(out[idx].text, sizeof(out[idx].text),
                     (const char*)content);
    idx++;
  }
  *count = idx;
  sqlite3_finalize(stmt);
  return true;
}

static bool sqlite_update_message(chat_storage_t* self, const chat_message_t* message) {
  sqlite_backend_t* backend = (sqlite_backend_t*)self->backend_data;
  const char* sql = "UPDATE messages SET content = ?, is_read = ? WHERE chat_id = ? AND id = ?;";
  sqlite3_stmt* stmt;
  int rc = sqlite3_prepare_v2(backend->db, sql, -1, &stmt, NULL);
  if (rc != SQLITE_OK) return false;
  sqlite3_bind_text(stmt, 1, message->text, -1, SQLITE_STATIC);
  sqlite3_bind_int(stmt, 2, message->is_read ? 1 : 0);
  sqlite3_bind_int(stmt, 3, message->chat_id);
  sqlite3_bind_int(stmt, 4, message->id);
  rc = sqlite3_step(stmt);
  sqlite3_finalize(stmt);
  return rc == SQLITE_DONE;
}

static bool sqlite_delete_message(chat_storage_t* self, uint32_t chat_id,
                                  uint32_t id) {
  sqlite_backend_t* backend = (sqlite_backend_t*)self->backend_data;
  const char* sql = "DELETE FROM messages WHERE chat_id = ? AND id = ?;";
  sqlite3_stmt* stmt;
  int rc = sqlite3_prepare_v2(backend->db, sql, -1, &stmt, NULL);
  if (rc != SQLITE_OK) return false;
  sqlite3_bind_int(stmt, 1, chat_id);
  sqlite3_bind_int(stmt, 2, id);
  rc = sqlite3_step(stmt);
  sqlite3_finalize(stmt);
  return rc == SQLITE_DONE;
}
// MESSAGE
// CHAT
static uint32_t sqlite_chat_count(chat_storage_t* self) {
  sqlite_backend_t* backend = (sqlite_backend_t*)self->backend_data;
  const char* sql = "SELECT COUNT(*) FROM chats;";
  sqlite3_stmt* stmt;
  int rc = sqlite3_prepare_v2(backend->db, sql, -1, &stmt, NULL);
  if (rc != SQLITE_OK) return 0;
  uint32_t count = 0;
  if (sqlite3_step(stmt) == SQLITE_ROW) {
    count = sqlite3_column_int(stmt, 0);
  }
  sqlite3_finalize(stmt);
  return count;
}

static bool sqlite_create_chat(chat_storage_t* self, const chat_t* chat) {
  sqlite_backend_t* backend = (sqlite_backend_t*)self->backend_data;
  const char* sql = "INSERT INTO chats (id, name) VALUES (?, ?);";
  sqlite3_stmt* stmt;
  int rc = sqlite3_prepare_v2(backend->db, sql, -1, &stmt, NULL);
  if (rc != SQLITE_OK) return false;
  sqlite3_bind_int(stmt, 1, chat->id);
  sqlite3_bind_text(stmt, 2, chat->name, -1, SQLITE_STATIC);
  rc = sqlite3_step(stmt);
  sqlite3_finalize(stmt);
  return rc == SQLITE_DONE;
}

static bool sqlite_update_chat(chat_storage_t* self, chat_t chat) {
  sqlite_backend_t* backend = (sqlite_backend_t*)self->backend_data;
  const char* sql = "UPDATE chats SET name = ? WHERE id = ?;";
  sqlite3_stmt* stmt;
  int rc = sqlite3_prepare_v2(backend->db, sql, -1, &stmt, NULL);
  if (rc != SQLITE_OK) return false;
  sqlite3_bind_text(stmt, 1, chat.name, -1, SQLITE_STATIC);
  sqlite3_bind_int(stmt, 2, chat.id);
  rc = sqlite3_step(stmt);
  sqlite3_finalize(stmt);
  return rc == SQLITE_DONE;
}

static chat_t* sqlite_get_chat(chat_storage_t* self, uint32_t id) {
  sqlite_backend_t* backend = (sqlite_backend_t*)self->backend_data;
  const char* sql = "SELECT * FROM chats WHERE id = ?;";
  sqlite3_stmt* stmt;
  int rc = sqlite3_prepare_v2(backend->db, sql, -1, &stmt, NULL);
  if (rc != SQLITE_OK) return NULL;
  sqlite3_bind_int(stmt, 1, id);
  chat_t* chat = NULL;
  if (sqlite3_step(stmt) == SQLITE_ROW) {
    chat = malloc(sizeof(chat_t));
    if (chat) {
      chat->id = sqlite3_column_int(stmt, 0);
      const unsigned char* name = sqlite3_column_text(stmt, 1);
      copy_string_safe(chat->name, sizeof(chat->name), (const char*)name);

      // Load message count
      const char* count_sql =
          "SELECT COUNT(*) FROM messages WHERE chat_id = ?;";
      sqlite3_stmt* count_stmt;
      if (sqlite3_prepare_v2(backend->db, count_sql, -1, &count_stmt,
                             NULL) == SQLITE_OK) {
        sqlite3_bind_int(count_stmt, 1, chat->id);
        if (sqlite3_step(count_stmt) == SQLITE_ROW) {
          chat->message_count = sqlite3_column_int(count_stmt, 0);
        }
        sqlite3_finalize(count_stmt);
      }

      // Load messages into array
      const char* load_msgs_sql =
          "SELECT * FROM messages WHERE chat_id = ? ORDER BY id LIMIT ?;";
      sqlite3_stmt* msg_stmt;
      if (sqlite3_prepare_v2(backend->db, load_msgs_sql, -1, &msg_stmt,
                             NULL) == SQLITE_OK) {
        sqlite3_bind_int(msg_stmt, 1, chat->id);
        sqlite3_bind_int(msg_stmt, 2, chat->message_count);
        uint32_t loaded = 0;
        while (loaded < chat->message_count &&
               loaded < CHAT_MAX_MESSAGES &&
               sqlite3_step(msg_stmt) == SQLITE_ROW) {
          chat->messages[loaded] = malloc(sizeof(chat_message_t));
          if (chat->messages[loaded]) {
            chat->messages[loaded]->id = sqlite3_column_int(msg_stmt, 0);
            chat->messages[loaded]->chat_id = sqlite3_column_int(msg_stmt, 1);
            chat->messages[loaded]->is_sender =
                sqlite3_column_int(msg_stmt, 2) == 1 ? true : false;
            chat->messages[loaded]->is_read =
                sqlite3_column_int(msg_stmt, 3) == 1 ? true : false;
            const unsigned char* txt =
                sqlite3_column_text(msg_stmt, 4);
            copy_string_safe(chat->messages[loaded]->text,
                             sizeof(chat->messages[loaded]->text),
                             (const char*)txt);
            loaded++;
          }
        }
        chat->message_count = loaded;
        sqlite3_finalize(msg_stmt);
      }
    }
  }
  sqlite3_finalize(stmt);
  return chat;
}

static bool sqlite_get_chats(chat_storage_t* self, chat_t* out,
                              uint32_t* count) {
  if (!out || !count) return false;
  memset(out, 0, *count * sizeof(chat_t));
  sqlite_backend_t* backend = (sqlite_backend_t*)self->backend_data;
  const char* sql = "SELECT * FROM chats LIMIT ?;";
  sqlite3_stmt* stmt;
  int rc = sqlite3_prepare_v2(backend->db, sql, -1, &stmt, NULL);
  if (rc != SQLITE_OK) return false;
  sqlite3_bind_int(stmt, 1, *count);
  uint32_t idx = 0;
  while (idx < *count && sqlite3_step(stmt) == SQLITE_ROW) {
    out[idx].id = sqlite3_column_int(stmt, 0);
    const unsigned char* name = sqlite3_column_text(stmt, 1);
    copy_string_safe(out[idx].name, sizeof(out[idx].name), (const char*)name);

    // Load message count
    const char* count_sql =
        "SELECT COUNT(*) FROM messages WHERE chat_id = ?;";
    sqlite3_stmt* count_stmt;
    if (sqlite3_prepare_v2(backend->db, count_sql, -1, &count_stmt,
                           NULL) == SQLITE_OK) {
      sqlite3_bind_int(count_stmt, 1, out[idx].id);
      if (sqlite3_step(count_stmt) == SQLITE_ROW) {
        out[idx].message_count = sqlite3_column_int(count_stmt, 0);
      }
      sqlite3_finalize(count_stmt);
    }

    // Load messages into array
    const char* load_msgs_sql =
        "SELECT * FROM messages WHERE chat_id = ? ORDER BY id LIMIT ?;";
    sqlite3_stmt* msg_stmt;
    if (sqlite3_prepare_v2(backend->db, load_msgs_sql, -1, &msg_stmt,
                           NULL) == SQLITE_OK) {
      sqlite3_bind_int(msg_stmt, 1, out[idx].id);
      sqlite3_bind_int(msg_stmt, 2, out[idx].message_count);
      uint32_t loaded = 0;
      while (loaded < out[idx].message_count &&
             loaded < CHAT_MAX_MESSAGES &&
             sqlite3_step(msg_stmt) == SQLITE_ROW) {
        out[idx].messages[loaded] = malloc(sizeof(chat_message_t));
        if (out[idx].messages[loaded]) {
          out[idx].messages[loaded]->id = sqlite3_column_int(msg_stmt, 0);
          out[idx].messages[loaded]->chat_id = sqlite3_column_int(msg_stmt, 1);
          out[idx].messages[loaded]->is_sender =
              sqlite3_column_int(msg_stmt, 2) == 1 ? true : false;
          out[idx].messages[loaded]->is_read =
              sqlite3_column_int(msg_stmt, 3) == 1 ? true : false;
          const unsigned char* txt =
              sqlite3_column_text(msg_stmt, 4);
          copy_string_safe(out[idx].messages[loaded]->text,
                           sizeof(out[idx].messages[loaded]->text),
                           (const char*)txt);
          loaded++;
        }
      }
      out[idx].message_count = loaded;
      sqlite3_finalize(msg_stmt);
    }

    idx++;
  }
  *count = idx;
  sqlite3_finalize(stmt);
  return true;
}

static bool sqlite_delete_chat(chat_storage_t* self, uint32_t id) {
  sqlite_backend_t* backend = (sqlite_backend_t*)self->backend_data;

  // Check if chat exists
  const char* check_sql = "SELECT COUNT(*) FROM chats WHERE id = ?;";
  sqlite3_stmt* check_stmt;
  if (sqlite3_prepare_v2(backend->db, check_sql, -1, &check_stmt,
                         NULL) == SQLITE_OK) {
    sqlite3_bind_int(check_stmt, 1, id);
    if (sqlite3_step(check_stmt) == SQLITE_ROW) {
      if (sqlite3_column_int(check_stmt, 0) == 0) {
        sqlite3_finalize(check_stmt);
        return false;
      }
    }
    sqlite3_finalize(check_stmt);
  }

  const char* del_msgs = "DELETE FROM messages WHERE chat_id = ?;";
  sqlite3_stmt* stmt;
  int rc = sqlite3_prepare_v2(backend->db, del_msgs, -1, &stmt, NULL);
  if (rc != SQLITE_OK) return false;
  sqlite3_bind_int(stmt, 1, id);
  rc = sqlite3_step(stmt);
  sqlite3_finalize(stmt);
  if (rc != SQLITE_DONE) return false;

  const char* sql2 = "DELETE FROM chats WHERE id = ?;";
  sqlite3_stmt* stmt2;
  int rc2 = sqlite3_prepare_v2(backend->db, sql2, -1, &stmt2, NULL);
  if (rc2 != SQLITE_OK) return false;
  sqlite3_bind_int(stmt2, 1, id);
  rc2 = sqlite3_step(stmt2);
  sqlite3_finalize(stmt2);
  return rc2 == SQLITE_DONE;
}
// CHAT
static const storage_v_table_t sqlite_vtable = {
  .open = sqlite_open,
  .close = sqlite_close,
  //CHAT
  .create_chat = sqlite_create_chat,
  .chat_count = sqlite_chat_count,
  .delete_chat = sqlite_delete_chat,
  .update_chat = sqlite_update_chat,
  .get_chat = sqlite_get_chat,
  .get_chats = sqlite_get_chats,

  //MESSAGE
  .create_message = sqlite_create_message,
  .delete_message = sqlite_delete_message,
  .get_message = sqlite_get_message,
  .update_message = sqlite_update_message,
  // ...
};

chat_storage_t* chat_storage_new_sqlite(const char* filename) {
  chat_storage_t* storage = malloc(sizeof(chat_storage_t));
  if (!storage) return NULL;
  sqlite_backend_t* backend = calloc(1, sizeof(sqlite_backend_t));
  if (!backend) {
    free(storage);
    return NULL;
  }
  storage->vtable = &sqlite_vtable;
  storage->backend_data = backend;

  if (!sqlite_open(storage, filename)) {
    free(storage);
    return NULL;
  }
  return storage;
}
