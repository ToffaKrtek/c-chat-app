#ifndef GUI_MODULE_H
#define GUI_MODULE_H

#include <stdbool.h>
#include <stdint.h>

#include "chat_module.h"

#define GUI_MAX_CHATS 100
#define GUI_MAX_MESSAGES_PER_CHAT 500
#define GUI_MAX_TEXT_LENGTH 1024
#define GUI_SIDEBAR_WIDTH 250
#define GUI_HEADER_HEIGHT 50
#define GUI_INPUT_HEIGHT 60

// GUI state
typedef struct {
  // Current selected chat
  uint32_t selected_chat_id;
  bool selected_chat_valid;

  // Chat list
  uint32_t chat_count;
  uint32_t chat_ids[GUI_MAX_CHATS];
  char chat_names[GUI_MAX_CHATS][CHAT_MAX_NAME_LENGTH];
  uint32_t chat_msg_counts[GUI_MAX_CHATS];
  bool chat_has_unread[GUI_MAX_CHATS];

  // Messages for selected chat
  uint32_t message_count;
  chat_message_t messages[GUI_MAX_MESSAGES_PER_CHAT];

  // Input
  char input_text[GUI_MAX_TEXT_LENGTH];
  bool input_focused;

  // Window
  int width;
  int height;

  // Scroll offsets
  float sidebar_scroll;
  float messages_scroll;

  // Create chat mode
  bool create_chat_mode;
  char new_chat_name[CHAT_MAX_NAME_LENGTH];

  // Storage pointer
  chat_storage_t* storage;
} gui_state_t;

// Initialize the GUI (creates storage, initializes window)
int gui_init(void);

// Run the main loop
int gui_run(void);

// Cleanup
void gui_shutdown(void);

// Refresh chat list from storage
void gui_refresh_chats(gui_state_t* state);

// Load messages for the selected chat
void gui_load_messages(gui_state_t* state);

// Send a message from the input field
void gui_send_message(gui_state_t* state);

// Create a new chat from the input field
void gui_create_new_chat(gui_state_t* state);

// Get current GUI state (for testing/debugging)
gui_state_t* gui_get_state(void);

#endif  // !GUI_MODULE_H
