# Fun Options: переключаемая система прыжка (Classique / Experimental)

## Цель
Добавить в главное меню пункт **Fun Options** → подменю с настройкой **Jump system** (`Classique` / `Experimental`), переключаемое по аналогии с разрешением. Выбор управляет логикой `Legoman::isOnGround()` через **указатель на функцию** (без ветвления каждый кадр).

## Зафиксированные решения (после уточнения с пользователем)
1. **Применение настройки** — как в Options: значение `staged`, применяется только по **«Save and return»**; **ESC** откатывает к прежнему значению. Указатель функции переключается именно в момент подтверждения.
2. **Правило арены** — **любой** контакт любой (прикреплённой) части тела с ареной даёт прыжок, без проверки направления нормали (стены тоже считаются).
3. **Пункт «Fun Options»** — **после** «Options»: `Start game, Options, Fun Options, Quit`.
4. **Persistвности нет** (как у `resolution`/`detail`) — только runtime; при старте программы всегда `Classique`.
5. **Coyote time** — присутствует, но `#define JUMP_COYOTE_FRAMES 0` (выключен по умолчанию, конфигурируется в исходнике).

## Экспериментальная логика isOnGround (правила)
Перебор глобального массива `contacts[0..contactcount]` (заполнен в `World::move()`; см. ниже про порядок вызовов):
- Для каждого контакта определить «свою» часть `mine` (одна из `head/torso/waist/lefthand/righthand/leftleg/rightleg`, и она **прикреплена** `attached`) и `other` — второй объект.
- Пропустить контакт, если `other` — тоже своя часть (intra-man; самоколлизия включена `fight.cpp:58`).
- **Rule 2 (арена):** если `other->getCollisionGroup() == COLLISIONGROUP_ARENA` → grounded (без проверки нормали).
- **Rule 1 (ноги от любого объекта):** если `mine` — `leftleg`/`rightleg` и `c->normal[1] > JUMP_GROUND_NORMAL_Y` → grounded (нормаль вверх = объект-опора снизу).
- Coyote: при grounded сбрасывать `coyoteframes = JUMP_COYOTE_FRAMES`; иначе если `coyoteframes > 0` — декремент и вернуть true.

## Порядок вызовов (важно)
В `fight.cpp` `man->update()` (строки 478–479) вызывается **до** `arenaworld->move()` (строка 528). Значит в момент `isOnGround()` массив `contacts` содержит контакты **предыдущего** кадра — это приемлемо (латентность 1 кадр). Никаких перестановок не требуется.

## Файлы для изменения
- `src/legoman.h` — объявления, define'ы.
- `src/legoman.cpp` — реализации + статический указатель.
- `src/menu.cpp` — структура меню, ввод, отрисовка.

---

## Задача 1 — `src/legoman.h`

В секцию `#define` рядом с `LEGHEIGHT` и т.д. (строки 12–16) добавить:
```cpp
#define JUMP_COYOTE_FRAMES 0      // 0 = coyote выключен; настрой здесь
#define JUMP_GROUND_NORMAL_Y 0.5f // мин. Y-компонента нормали "опора снизу" для Rule 1
```

В приватной части класса `Legoman` (рядом с `bool isOnGround(void);`, ~строка 127) добавить объявления:
```cpp
  bool isOnGroundClassique(void);
  bool isOnGroundExperimental(void);
  bool isOwnPart(Object *o);
  bool isOwnAttachedPart(Object *o);

  int coyoteframes;

  typedef bool (Legoman::*IsOnGroundFn)(void);
  static IsOnGroundFn isOnGroundImpl;
```
Реализацию `isOnGround` оставить в .cpp (см. Задачу 2).

В публичной части (рядом с `jump()`/`void hit()`, ~строка 159) добавить:
```cpp
  static void setJumpSystem(int mode); // 0 = Classique, 1 = Experimental
```

---

## Задача 2 — `src/legoman.cpp`

`collision.h` уже включён (строка 11) — `contacts`, `contactcount`, `Contact`, `COLLISIONGROUP_ARENA` доступны.

**2a.** Статический указатель + диспетчер (файл-скоп, рядом с существующей `isOnGround`, ~строка 920):
```cpp
Legoman::IsOnGroundFn Legoman::isOnGroundImpl = &Legoman::isOnGroundClassique;

bool Legoman::isOnGround(void) {
  return (this->*isOnGroundImpl)();
}

void Legoman::setJumpSystem(int mode) {
  isOnGroundImpl = (mode == 1) ? &Legoman::isOnGroundExperimental
                               : &Legoman::isOnGroundClassique;
}
```

**2b.** Хелперы принадлежности:
```cpp
bool Legoman::isOwnPart(Object *o) {
  return o == head || o == torso || o == waist || o == lefthand ||
         o == righthand || o == leftleg || o == rightleg;
}
bool Legoman::isOwnAttachedPart(Object *o) {
  if (!isOwnPart(o)) return false;
  return ((BodyPart *)o)->attached; // Legoman — friend BodyPart
}
```

**2c.** Текущую реализацию переименовать в `isOnGroundClassique` (тело без изменений, `legoman.cpp:920-930`):
```cpp
bool Legoman::isOnGroundClassique(void) {
  // ...существующее тело (высота таза WAISTHEIGHT+1.5 + fabs(torso->momentum[1])>10)...
}
```

**2d.** Новая экспериментальная реализация:
```cpp
bool Legoman::isOnGroundExperimental(void) {
  bool touching = false;
  for (int i = 0; i < contactcount; i++) {
    Contact *c = &contacts[i];
    Object *mine = NULL, *other = NULL;
    if (isOwnAttachedPart(c->object1)) { mine = c->object1; other = c->object2; }
    else if (isOwnAttachedPart(c->object2)) { mine = c->object2; other = c->object1; }
    else continue;

    if (isOwnPart(other)) continue; // игнор intra-man

    // Rule 2: любая прикреплённая часть касается арены (любая нормаль)
    if (other != NULL && other->getCollisionGroup() == COLLISIONGROUP_ARENA) {
      touching = true; break;
    }
    // Rule 1: нога опирается на любой внешний твёрдый объект (нормаль вверх)
    if ((mine == leftleg || mine == rightleg) &&
        c->normal[1] > JUMP_GROUND_NORMAL_Y) {
      touching = true; break;
    }
  }

  if (touching) { coyoteframes = JUMP_COYOTE_FRAMES; return true; }
  if (coyoteframes > 0) { coyoteframes--; return true; }
  return false;
}
```

**2e.** Инициализация `coyoteframes = 0;` в конструкторе `Legoman` рядом с `jumpphase = 0;` (`legoman.cpp:346`).

---

## Задача 3 — `src/menu.cpp`

**3a. Define'ы режимов/индексов** (рядом с `MODEMAIN`/`OPTIONSRESOLUTION`, ~строки 290–300):
```cpp
#define MODEFUNOPTIONS 2

#define MAINFUNOPTIONS 2   // новый пункт; MAINQUIT теперь 3
// (переопределить MAINQUIT 2 -> 3)

#define FUNOPTIONSJUMP 0
#define FUNOPTIONSRETURN 1
```
Заменить `#define MAINQUIT 2` → `#define MAINQUIT 3`.

**3b. Глобальное состояние** (рядом с `int resolution`, ~строка 313):
```cpp
int jumpsystem = 0;            // 0 = Classique, 1 = Experimental
int oldjumpsystem = 0;
#define JUMPSYSTEMCOUNT 2
char *jumpsystems[JUMPSYSTEMCOUNT] = {"Classique", "Experimental"};
```

**3c. Функции навигации** (рядом с `menuOptions`, ~строка 362):
```cpp
void menuFunOptions(void) {
  interpolator = 0.0;
  menumode = MODEFUNOPTIONS;
  menuoption = FUNOPTIONSJUMP;
  obx1 = bx1; oby1 = by1; obx2 = bx2; oby2 = by2;
  oldjumpsystem = jumpsystem;
}
void menuJumpSystem(int dir) {
  jumpsystem += dir;
  if (jumpsystem < 0) jumpsystem = 0;
  if (jumpsystem >= JUMPSYSTEMCOUNT) jumpsystem = JUMPSYSTEMCOUNT - 1;
}
```

**3d. `calculateMenu` — размеры/рамки.** В `switch (menumode)` (~строка 445) изменить `case MODEMAIN: maxoption = 2;` → `maxoption = 3;` и добавить:
```cpp
  case MODEFUNOPTIONS:
    maxoption = 1;
    bx1 = 0.1; by1 = 0.3; bx2 = 0.9; by2 = 0.8;
    break;
```

**3e. `calculateMenu` — обработка ввода.**
- `keys[SDLK_LEFT]/RIGHT` — добавить к `switch (menumode)` (рядом с `case MODEOPTIONS`, ~строки 496–528) ветвь:
  ```cpp
  case MODEFUNOPTIONS:
    switch (menuoption) {
    case FUNOPTIONSJUMP: menuJumpSystem(dir /* -1 или +1 */); break;
    }
    break;
  ```
- `keys[SDLK_ESCAPE]` — в `switch (menumode)` (~строка 532) добавить:
  ```cpp
  case MODEFUNOPTIONS:
    selectsound->play();
    jumpsystem = oldjumpsystem;   // откат staged-значения
    menuMain();
    break;
  ```
- `keys[SDLK_RETURN]` — в `switch (menumode)` (~строка 551):
  - в `case MODEMAIN:` добавить `case MAINFUNOPTIONS: menuFunOptions(); break;`
  - добавить `case MODEFUNOPTIONS:`:
    ```cpp
    switch (menuoption) {
    case FUNOPTIONSRETURN:
      Legoman::setJumpSystem(jumpsystem); // применить указатель
      menuMain();
      break;
    // FUNOPTIONSJUMP:ENTER — без действия (apply только на return)
    }
    break;
    ```

**3f. `drawMenu` — отрисовка.**
- `case MODEMAIN` (~строка 695): 4 пункта вместо 3. Тексты по y `0.50/0.62/0.74/0.86` (`Start game`, `Options`, `Fun Options`, `Quit`); блок выбора `switch (menuoption)` дополнить `case 3` и пересчитать y-рамки (`y1/y2` шагом 0.12: `0.50/0.62`, `0.62/0.74`, `0.74/0.86`, `0.86/0.96`). `x1=0.04; x2=0.67;` оставить.
- Добавить `case MODEFUNOPTIONS:` (рядом с `case MODEOPTIONS`, ~строка 718):
  ```cpp
  case MODEFUNOPTIONS: {
    char jumpstring[40];
    sprintf(jumpstring, "Jump system: %s", jumpsystems[jumpsystem]);
    print(0.12, 0.40, jumpstring, 0.07);
    print(0.12, 0.60, "Save and return", 0.07);
    x1 = 0.11; x2 = 0.89;
    switch (menuoption) {
    case 0: y1 = 0.40; y2 = 0.50; break;
    case 1: y1 = 0.60; y2 = 0.70; break;
    }
    break;
  }
  ```

---

## Проверка (validation)
1. Сборка (см. способ сборки проекта — проверить наличие `Makefile`/CMake; собрать, устранить ошибки/предупреждения).
2. Запуск → главное меню: 4 пункта, «Fun Options» между Options и Quit, рамка перемещается по всем четырём, Enter открывает подменю.
3. В Fun Options: перелистывание `Classique↔Experimental` звуком; **ESC** возвращает в главное и сбрасывает staged-значение.
4. **«Save and return»** при `Experimental`: проверить в бою, что прыжок разрешается контактом с ареной любой частью (в т.ч. руками/торсом) и опорой ног на противнике/блоках; оторванные части не дают упора.
5. **«Save and return»** при `Classique`: поведение прыжка идентично исходному.
6. Несколько раз сменить режим между раундами — указатель переключается корректно (нет «залипания» режима).

## Риски / заметки
- **Знак нормали.** Из `handleCollision` (`collision.cpp:93`, `dot = deltavelocity·normal`, срабатывает при `dot < 0`) следует, что для падающей на пол ноги нормаль указывает **вверх** (`normal[1] > 0`). Если эмпирически окажется иначе — инвертировать порог в Rule 1 (`c->normal[1] < -JUMP_GROUND_NORMAL_Y`). Rule 2 от знака не зависит.
- **Кулдаун прыжка** в `Legoman::update()` (`legoman.cpp:662`, условие `torso->momentum[1] < 0 && isOnGround()`) остаётся общим для обоих режимов — вне объёма задачи; при Experimental coyote применяется внутри `isOnGround`, поэтому влияет только на этот кулдаун (единственный вызыватель).
- **`coyoteframes`** при `JUMP_COYOTE_FRAMES == 0`: ветка coyote фактически не срабатывает (сразу `0`, декремент до -1 и `>0` ложно) — поведение равно чистому контакту.
- Самоколлизия `MAN↔MAN`/`MANHAND↔MANHAND` учтена фильтром `isOwnPart(other)` (свои части не дают «опору на себя»).
