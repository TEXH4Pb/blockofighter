# Поддержка геймпадов (XInput) в BlockoFighter

## Контекст и решения

Игра — 3D- файтинг на двоих на **SDL 1.2**. Ввод сейчас идёт через единый глобальный
`bool keys[SDLK_LAST]` (`src/main.cpp:56`), обновляемый в `processEvents()` и читаемый напрямую:
- навигация по меню — `src/menu.cpp` (`calculateMenu`, ~`menu.cpp:468`);
- управление игроками — `src/fight.cpp` (`calculateFight`, `fight.cpp:452-483`), привязки клавиш
  объявлены как глобальные `SDLKey playerN*` в `fight.cpp:347-359`.

Принятые решения:
1. **Подход**: тонкий модуль поверх Win32 **XInput** (`xinput9_1_0.dll`, динамическая загрузка),
   поверх SDL 1.2. Видеослой и событийный цикл не трогаем. Геймпадный ввод — Windows-only;
   на других ОС модуль компилируется в безопасные заглушки (работает только клавиатура).
2. **Привязка устройства к игроку**: экран привязки **перед каждым боем** — каждый игрок нажимает
   любую кнопку на своём геймпаде (Enter = играть на клавиатуре).
3. **Клавиатура остаётся параллельной** с геймпадами (оба источника OR'ятся).
4. **Управление дискретное**: стики/триггеры трактуется как нажато/не нажано через deadzone.
5. **Маппинг действий фиксирован** (стандарт Xbox): Left stick X = поворот, Left stick Y =
   ходьба вперёд/назад, D-pad = дубль стика, A = прыжок, X (или RT, или RB) = удар.

## План реализации

### 1. Модуль XInput: `src/xinput.h`, `src/xinput.cpp`
Весь код под `#ifdef WIN32`; на других платформах — пустые inline-заглушки.

`xinput.h` (API):
- `bool xinputInit(void);` — один раз `LoadLibraryA("xinput9_1_0.dll")` + `GetProcAddress` для
  `XInputGetState` (и опц. `XInputGetCapabilities`). Возвращает true, если DLL и точка входа есть.
- `void xinputShutdown(void);` — `FreeLibrary`.
- `bool xinputIsAvailable(void);` — инициализировано ли.
- `bool xinputIsConnected(int slot);` — slot 0..3 (по `XInputGetCapabilities`/`dwPacketNumber`).
- `int  xinputFirstPressedSlot(void);` — индекс слота, на котором с прошлого опроса появилась
  **новая** нажатая кнопка (для экрана привязки), или -1. Хранит предыдущую битмаску кнопок на
  слот внутри модуля для edge-детекта.
- `bool xinputPoll(int slot, bool &forward, bool &backward, bool &left, bool &right, bool &jump, bool &hit);`
  — читает `XInputGetState`, применяет deadzone (left thumb: |val| > 7849 из 32768; триггер: > 30),
  заполняет 6 булевых действий по фиксированному маппингу. Возвращает false, если слот не подключён.

Константы кнопок/осей — стандартные макросы XInput (`XINPUT_GAMEPAD_A`, `XINPUT_GAMEPAD_LEFT_THUMB`
и т.д.); определить их локально в `xinput.cpp`, чтобы не тянуть `<xinput.h>` в заголовок.

### 2. Хранение привязок и пер-фрейм сборка ввода
В `fight.cpp` добавить глобальные:
```cpp
int player1PadSlot = -1;  // -1 = клавиатура
int player2PadSlot = -1;
```
и объявить их `extern` в `fight.h`. Сбрасывать/переустанавливать из экрана привязки.

В `calculateFight` (`fight.cpp:452-483`) для каждого игрока собирать действия так:
```cpp
bool kbL=keys[player1left], ...;                       // как сейчас
bool gF=false,gB=false,gL=false,gR=false,gJ=false,gH=false;
if (player1PadSlot>=0) xinputPoll(player1PadSlot,gF,gB,gL,gR,gJ,gH);
bool L=kbL||gL, R=kbR||gR, F=kbF||gF, Bk=kbB||gB, J=kbJ||gJ, H=kbH||gH;
```
Далее логика `turn/walk/jump/hit` без изменений, но по объединённым флагам. Аналогично для `man2`.
Вынести сборку в локальную helper-функцию, чтобы не дублировать код для двух игроков.

### 3. Новый режим `BINDMODE` (экран привязки)
В `run.h` добавить `#define BINDMODE 4`. В `run.cpp` `calculateFrame`/`drawFrame` — добавить ветки
`case BINDMODE: calculateBind(fc); / drawBind(fc);` (с include `bind.h`).

Новые `src/bind.h`, `src/bind.cpp`:
- состояния: `BIND_P1`, `BIND_P2`, `BIND_FADEOUT`;
- `void startBind(void);` — сброс состояния, `player1PadSlot=player2PadSlot=-1`;
- `void calculateBind(int framecount);`:
  - `BIND_P1`: рисуется «Player 1: press any button on your gamepad / Enter = keyboard».
    Каждый кадр: `int s=xinputFirstPressedSlot();` — если `s>=0` и не занят → `player1PadSlot=s`,
    play `selectsound`, переход `BIND_P2`. Если `keys[SDLK_RETURN]` (edge) → `player1PadSlot=-1`,
    `BIND_P2`. `keys[SDLK_ESCAPE]` (edge) → назад в `MENUMODE` (`menuRestart`).
  - `BIND_P2`: аналогично, но игнорировать слот, уже занятый игроком 1 (`player1PadSlot`).
    По завершении → `BIND_FADEOUT` (короткий fade-счётчик).
  - `BIND_FADEOUT`: по окончании → `changeGameMode(FIGHTMODE); startFight();`.
- `void drawBind(int framecount);` — `enable2D`, фон/затемнение + текст инструкций (через `print`),
  подсветка текущего шага; `disable2D`. Учесть `fightfade`-подобный fade.
- `extern bool bindPressed;` (или переиспользовать паттерн `pressed` из меню) для edge-детекта клавиш.

Текст: «Player 1 — press any button on your controller (Enter = keyboard)» / то же для Player 2.

### 4. Маршрут из меню в режим привязки
В `menu.cpp` `menuStartGame2()` (~`menu.cpp:353`) сейчас сразу `changeGameMode(FIGHTMODE); startFight();`.
Заменить на `changeGameMode(BINDMODE); startBind();` (include `bind.h` и `run.h`).
`startFight()` вызывается теперь из `bind.cpp` после fade.

### 5. Инициализация/завершение XInput
- В `main.cpp` `main()` после `SDL_Init` вызвать `xinputInit();` (include `xinput.h`).
  Не критично для запуска: если DLL недоступна — геймпады просто отключены, клавиатура работает.
- В `exitProgram()` (`main.cpp:27`) — `xinputShutdown();` перед `SDL_Quit()`.

### 6. CMake
`aux_source_directory(src SRC_LIST)` (`CMakeLists.txt:39`) уже подхватит `xinput.cpp`/`bind.cpp`
автоматически. Дополнительных библиотек не нужно (XInput грузится динамически). Убедиться, что
модуль компилируется и на non-Windows (заглушки под `#ifndef WIN32`) — текущая сборка Windows-only,
поэтому достаточно `#ifdef WIN32`-охраны.

## Точки редактирования (summary)
- Новые файлы: `src/xinput.h`, `src/xinput.cpp`, `src/bind.h`, `src/bind.cpp`.
- `src/run.h` — `#define BINDMODE 4`.
- `src/run.cpp` — ветки `BINDMODE` в `calculateFrame`/`drawFrame`, include `bind.h`.
- `src/fight.cpp` — `player1PadSlot/player2PadSlot`, сборка объединённого ввода в `calculateFight`.
- `src/fight.h` — `extern int player1PadSlot, player2PadSlot;`.
- `src/menu.cpp` — `menuStartGame2()` → переход в `BINDMODE`.
- `src/main.cpp` — `xinputInit()` в `main()`, `xinputShutdown()` в `exitProgram()`.

## Риски и крайние случаи
- **Повторный выбор слота**: P2 не может занять слот P1 (фильтр в `BIND_P2`).
- **Отключение геймпада во время боя**: `xinputPoll` вернёт false → останется только клавиатура
  для этого игрока (не крашит).
- **Edge-детект**: меню использует глобальный `pressed`; для bind-экрана нужен свой флаг, чтобы
  Enter/Escape не «пролетали». Кнопки геймпада детектятся через `xinputFirstPressedSlot()` (внутр. битмаска).
- **Без XInput (Wine/старая ОС)**: `xinputInit()` false → bind-экран предлагает Enter, игра идёт на клавиатуре.
- **`keys[SDLK_ESCAPE]` в бою** (`fight.cpp:485`) — оставить как есть.

## Валидация
1. Сборка: перегенерировать CMake, собрать (MSVC). Проверить, что `xinput.cpp`/`bind.cpp` вошли в цель.
2. Без геймпада: запуск → Start game → bind-экран → Enter для обоих → бой идёт как раньше на клавиатуре.
3. С одним геймпадом: P1 жмёт кнопку на геймпаде → управляет стиком/кнопками; P2 на клавиатуре.
4. С двумя геймпадами: P1 и P2 привязываются каждый к своему; кнопка P2 на слоте P1 игнорируется.
5. Проверить deadzone: стик в покое не вызывает движения; лёгкие наклоны не дребезжат.
6. Прыжок/удар срабатывают (внутр. кулдаун в `legoman.cpp` без изменений).
7. ESC на bind-экране → возврат в меню; ESC в бою → выход в меню (без регресса).
