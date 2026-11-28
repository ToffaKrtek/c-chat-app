# C-Chat App — Context & Task List

## 🎯 Цель проекта

Десктопный чат на C с GUI (GLFW + OpenGL + Clay), persistent storage (SQLite) и модульной архитектурой. Разработка ведётся по TDD (Red → Green → Refactoring).

---

## 🏗 Архитектура

```
src/
├── main.c                  # Точка входа
├── chat/                   # Бизнес-логика чата
│   ├── chat_module.h       # Публичный API
│   ├── chat_api.c          # API чатов (CRUD)
│   ├── message_api.c       # API сообщений (CRUD)
│   ├── chat_storage.h      # VTable storage interface
│   ├── storage_memory.c    # Memory backend
│   ├── storage_sqlite.c    # SQLite backend
│   └── tests/              # Criterion тесты
│       ├── test_chat_api.c
│       └── test_message_api.c
└── gui/                    # Графический интерфейс
    ├── gui_module.h        # Публичный API
    └── layout.c            # Clay UI + GLFW loop
```

**Ключевые паттерны:**
- Strategy (storage vtable) — memory / SQLite swap без изменений API
- C-стиль OOP: struct + vtable + `self` first param
- TDD: тесты пишутся до реализации

---

## 📋 Список задач

### Phase 1: Chat Module (Core) ✅

| # | Задача | Статус | Примечания |
|---|--------|--------|------------|
| 1.1 | Storage interface (vtable) | ✅ DONE | `chat_storage.h` — open/close, chat CRUD, message CRUD |
| 1.2 | Memory backend | ✅ DONE | `storage_memory.c` — in-memory arrays |
| 1.3 | Chat CRUD API | ✅ DONE | create, delete, get, get_all |
| 1.4 | Message CRUD API | ✅ DONE | create, delete, read, update |
| 1.5 | Chat tests | ✅ DONE | `test_chat_api.c` — 11 тестов |
| 1.6 | Message tests | ✅ DONE | `test_message_api.c` — 8 тестов |

### Phase 2: Chat Module (Fixes & Completeness) 🟢 IN PROGRESS

| # | Задача | Статус | Примечания |
|---|--------|--------|------------|
| 2.1 | **FIX:** `chat_message_t` — поля `text` vs `content` mismatch | ✅ DONE | Заменено на `text` везде, добавлена `copy_string_safe` |
| 2.2 | **FIX:** `sqlite_delete_chat` — double declaration of `stmt` и `rc` | ✅ DONE | Переименованы во `stmt2`/`rc2` |
| 2.3 | **FIX:** `sqlite_open` — `sqlite_close` вместо `sqlite3_close` | ✅ DONE | Исправлено на `sqlite3_close` |
| 2.4 | **FIX:** `sqlite_get_chat` / `sqlite_get_chats` — `name` как `char*` vs `char[128]` | ✅ DONE | Заменено на `copy_string_safe` |
| 2.5 | **TODO:** SQLite: загрузка сообщений при `get_chat` / `get_chats` | ✅ DONE | Messages загружаются в `chat->messages[]` |
| 2.6 | **TODO:** `chat_storage_free` — освобождение отдельных messages и chats | ✅ DONE | Добавлены `memory_free_chat` и `sqlite_free_chat`, cleanup в `memory_close` |
| 2.7 | **FIX:** `memory_delete_chat` — не clean up messages | ✅ DONE | Free messages перед удалением чата |
| 2.8 | **FIX:** `chat_get_all` — copy-by-value для chat_t с pointer fields | 🟡 TODO | `out[i] = *(backend->chats[i])` — shallow copy, messages не скопируются |
| 2.9 | **TODO:** Добавить `update_chat` в API (есть в vtable, нет в API) | ✅ DONE | Добавлена `chat_update()` в API, реализована для memory и SQLite |
| 2.10 | **FIX:** SQL syntax — trailing comma в CREATE TABLE messages | ✅ DONE | Убрана запятая перед `);` |
| 2.11 | **FIX:** `sqlite_delete_chat` — DELETE без проверки existence | ✅ DONE | Добавлена проверка COUNT(*) перед удалением |
| 2.12 | **FIX:** `chat_storage_new_sqlite` — signature mismatch | ✅ DONE | Добавлен параметр `filename`, вызов `sqlite_open` |
| 2.13 | **ADD:** SQLite storage tests | ✅ DONE | 17 тестов в `test_sqlite_storage.c` |
| 2.14 | **ADD:** update_chat tests | ✅ DONE | 5 тестов в `test_update_chat.c` |

### Phase 3: GUI Module (Clay + Chat Integration) 🟡 PLANNED

| # | Задача | Статус | Примечания |
|---|--------|--------|------------|
| 3.1 | Список чатов (sidebar) | 🟡 TODO | Clay layout: scrollable list of chats |
| 3.2 | Область сообщений | 🟡 TODO | Scrollable message list с разделением sender/receiver |
| 3.3 | Поле ввода + отправка | 🟡 TODO | Text input + Enter to send |
| 3.4 | Создание нового чата | 🟡 TODO | Dialog / inline input |
| 3.5 | Статусы прочтения (read indicators) | 🟡 TODO | Mark messages as read on view |
| 3.6 | Удаление чатов / сообщений | 🟡 TODO | Delete buttons with confirmation |
| 3.7 | GUI tests | 🟡 TODO | `test_gui/` — mockable layout tests |

### Phase 4: Networking & Polish 🔮 FUTURE

| # | Задача | Статус | Примечания |
|---|--------|--------|------------|
| 4.1 | Multi-user / network layer | 🔮 BACKLOG | TCP/UDP или WebSocket |
| 4.2 | End-to-end encryption | 🔮 BACKLOG | AES-256 / libsodium |
| 4.3 | Settings / preferences | 🔮 BACKLOG | Theme, font, keyboard shortcuts |
| 4.4 | Packaging (deb/rpm/AppImage) | 🔮 BACKLOG | CI/CD pipeline |

---

## 🐛 Известные баги

1. **`chat_get_all`** — shallow copy: `out[i] = *(backend->chats[i])` копирует pointers, но не данные. Для memory backend это означает что `out[].messages[]` не заполняется.

2. **SQLite memory management**: `chat_storage_free` не освобождает chats/messages загруженные через `get_chat`/`get_chats` (выделяются через malloc в SQLite). Нужно добавить cleanup при закрытии storage.

---

## 🧪 Конфигурация тестирования

```bash
# Запуск тестов
cd build && ctest --output-on-failure

# Или напрямую
./build/test_chat
```

Фреймворк: **Criterion** (`pkg_check_modules(CRITERION REQUIRED criterion)`)

---

## 🔧 Зависимости

- **C17** (CMake C_STANDARD 17)
- **SDL2** (FetchContent, release-2.30.0)
- **GLFW3** (system package, find_package)
- **OpenGL** (system package, find_package)
- **Clay** (FetchContent, header-only UI)
- **SQLite3** (system package, pkg_check_modules)
- **Criterion** (system package, pkg_check_modules)

---

## 📐 Conventions

- **Naming**: `module_item` (snake_case), `Module_Type_t` для struct
- **Error handling**: `EXIT_SUCCESS` / `EXIT_FAILURE`, `NULL` для pointer failures
- **Memory**: `calloc` для new, `free` для dispose. Caller owns returned pointers.
- **Strings**: `snprintf` для safe copy, fixed-size buffers where possible
- **Tests**: `Test(group, name, .init = setup, .fini = teardown)`
- **TDD**: Red (fail) → Green (pass) → Refactor (clean)
