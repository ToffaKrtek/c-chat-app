#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>

#include "gui/gui_module.h"
#include "chat/chat_module.h"

int main(int argc, char* argv[]) {
  (void)argc;
  (void)argv;
  int result = gui_init();
  if (result != EXIT_SUCCESS) {
    return result;
  }
  result = gui_run();
  gui_shutdown();
  return result;
}
