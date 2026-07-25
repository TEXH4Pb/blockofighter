#include "xinput.h"

#ifdef WIN32

#include <windows.h>

/* ----- Local XInput definitions (avoids pulling <xinput.h> into the header) */

#define XINPUT_GAMEPAD_DPAD_UP          0x0001
#define XINPUT_GAMEPAD_DPAD_DOWN        0x0002
#define XINPUT_GAMEPAD_DPAD_LEFT        0x0004
#define XINPUT_GAMEPAD_DPAD_RIGHT       0x0008
#define XINPUT_GAMEPAD_START            0x0010
#define XINPUT_GAMEPAD_BACK             0x0020
#define XINPUT_GAMEPAD_LEFT_THUMB       0x0040
#define XINPUT_GAMEPAD_RIGHT_THUMB      0x0080
#define XINPUT_GAMEPAD_LEFT_SHOULDER    0x0100
#define XINPUT_GAMEPAD_RIGHT_SHOULDER   0x0200
#define XINPUT_GAMEPAD_A                0x1000
#define XINPUT_GAMEPAD_B                0x2000
#define XINPUT_GAMEPAD_X                0x4000
#define XINPUT_GAMEPAD_Y                0x8000

#define XINPUT_DEVTYPE_GAMEPAD 1
#define XINPUT_DEVSUBTYPE_GAMEPAD 1

#define XINPUT_CAPS_FFB_SUPPORTED 0x0001

typedef struct _XINPUT_GAMEPAD {
  WORD wButtons;
  BYTE bLeftTrigger;
  BYTE bRightTrigger;
  SHORT sThumbLX;
  SHORT sThumbLY;
  SHORT sThumbRX;
  SHORT sThumbRY;
} XINPUT_GAMEPAD;

typedef struct _XINPUT_STATE {
  DWORD dwPacketNumber;
  XINPUT_GAMEPAD Gamepad;
} XINPUT_STATE;

typedef struct _XINPUT_CAPABILITIES {
  BYTE Type;
  BYTE SubType;
  WORD Flags;
  XINPUT_GAMEPAD Gamepad;
  WORD Vibration;
} XINPUT_CAPABILITIES;

#define XINPUT_FLAG_GAMEPAD 0x00000001

typedef DWORD(WINAPI *PXInputGetState)(DWORD dwUserIndex, XINPUT_STATE *pState);
typedef DWORD(WINAPI *PXInputGetCapabilities)(DWORD dwUserIndex, DWORD dwFlags,
                                              XINPUT_CAPABILITIES *pCaps);

#define XINPUT_SLOTS 4

static HMODULE g_xinputDll = NULL;
static PXInputGetState g_XInputGetState = NULL;
static PXInputGetCapabilities g_XInputGetCapabilities = NULL;
static bool g_initialized = false;

/* Edge-detect: previous per-slot button bitmask (digital buttons only). */
static WORD g_prevButtons[XINPUT_SLOTS] = {0, 0, 0, 0};
static bool g_prevRT[XINPUT_SLOTS] = {false, false, false, false};

#define XINPUT_THUMB_DEADZONE 7849
#define XINPUT_TRIGGER_THRESHOLD 30

bool xinputInit(void) {
  if (g_initialized)
    return true;
  g_xinputDll = LoadLibraryA("xinput9_1_0.dll");
  if (!g_xinputDll)
    return false;
  g_XInputGetState = (PXInputGetState)GetProcAddress(g_xinputDll, "XInputGetState");
  g_XInputGetCapabilities =
      (PXInputGetCapabilities)GetProcAddress(g_xinputDll, "XInputGetCapabilities");
  if (!g_XInputGetState) {
    FreeLibrary(g_xinputDll);
    g_xinputDll = NULL;
    return false;
  }
  for (int i = 0; i < XINPUT_SLOTS; i++) {
    g_prevButtons[i] = 0;
    g_prevRT[i] = false;
  }
  g_initialized = true;
  return true;
}

void xinputShutdown(void) {
  if (g_xinputDll) {
    FreeLibrary(g_xinputDll);
    g_xinputDll = NULL;
  }
  g_XInputGetState = NULL;
  g_XInputGetCapabilities = NULL;
  g_initialized = false;
}

bool xinputIsAvailable(void) { return g_initialized; }

bool xinputIsConnected(int slot) {
  if (!g_initialized || slot < 0 || slot >= XINPUT_SLOTS)
    return false;
  XINPUT_STATE state;
  if (g_XInputGetState((DWORD)slot, &state) != ERROR_SUCCESS)
    return false;
  return true;
}

bool xinputPoll(int slot, bool &forward, bool &backward, bool &left, bool &right,
                bool &jump, bool &hit) {
  forward = backward = left = right = jump = hit = false;
  if (!g_initialized || slot < 0 || slot >= XINPUT_SLOTS)
    return false;

  XINPUT_STATE state;
  if (g_XInputGetState((DWORD)slot, &state) != ERROR_SUCCESS)
    return false;

  const XINPUT_GAMEPAD &gp = state.Gamepad;

  /* Left stick Y = walk forward/backward */
  if (gp.sThumbLY > XINPUT_THUMB_DEADZONE)
    forward = true;
  else if (gp.sThumbLY < -XINPUT_THUMB_DEADZONE)
    backward = true;

  /* Left stick X = turn left/right */
  if (gp.sThumbLX > XINPUT_THUMB_DEADZONE)
    right = true;
  else if (gp.sThumbLX < -XINPUT_THUMB_DEADZONE)
    left = true;

  /* D-pad doubles the stick */
  if (gp.wButtons & XINPUT_GAMEPAD_DPAD_UP)
    forward = true;
  if (gp.wButtons & XINPUT_GAMEPAD_DPAD_DOWN)
    backward = true;
  if (gp.wButtons & XINPUT_GAMEPAD_DPAD_LEFT)
    left = true;
  if (gp.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT)
    right = true;

  /* A = jump */
  if (gp.wButtons & XINPUT_GAMEPAD_A)
    jump = true;

  /* X / RT / RB = hit */
  if (gp.wButtons & XINPUT_GAMEPAD_X)
    hit = true;
  if (gp.wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER)
    hit = true;
  if (gp.bRightTrigger > XINPUT_TRIGGER_THRESHOLD)
    hit = true;

  return true;
}

/* Per-slot previous state for menu edge detection. */
static bool g_menuPrevUp[XINPUT_SLOTS];
static bool g_menuPrevDown[XINPUT_SLOTS];
static bool g_menuPrevLeft[XINPUT_SLOTS];
static bool g_menuPrevRight[XINPUT_SLOTS];
static bool g_menuPrevConfirm[XINPUT_SLOTS];
static bool g_menuPrevBack[XINPUT_SLOTS];

/* Per-slot previous state for Start/A system-button edge detection. */
static bool g_prevStart[XINPUT_SLOTS];
static bool g_prevA[XINPUT_SLOTS];

int xinputStartEdgeAny(void) {
  if (!g_initialized)
    return -1;
  for (int i = 0; i < XINPUT_SLOTS; i++) {
    XINPUT_STATE state;
    if (g_XInputGetState((DWORD)i, &state) != ERROR_SUCCESS) {
      g_prevStart[i] = false;
      continue;
    }
    bool cur = (state.Gamepad.wButtons & XINPUT_GAMEPAD_START) != 0;
    bool edge = cur && !g_prevStart[i];
    g_prevStart[i] = cur;
    if (edge)
      return i;
  }
  return -1;
}

int xinputAEdgeAny(void) {
  if (!g_initialized)
    return -1;
  for (int i = 0; i < XINPUT_SLOTS; i++) {
    XINPUT_STATE state;
    if (g_XInputGetState((DWORD)i, &state) != ERROR_SUCCESS) {
      g_prevA[i] = false;
      continue;
    }
    bool cur = (state.Gamepad.wButtons & XINPUT_GAMEPAD_A) != 0;
    bool edge = cur && !g_prevA[i];
    g_prevA[i] = cur;
    if (edge)
      return i;
  }
  return -1;
}

void xinputPollMenuEdge(bool &up, bool &down, bool &left, bool &right,
                        bool &confirm, bool &back) {
  up = down = left = right = confirm = back = false;
  if (!g_initialized)
    return;
  for (int i = 0; i < XINPUT_SLOTS; i++) {
    XINPUT_STATE state;
    if (g_XInputGetState((DWORD)i, &state) != ERROR_SUCCESS) {
      g_menuPrevUp[i] = g_menuPrevDown[i] = g_menuPrevLeft[i] =
          g_menuPrevRight[i] = g_menuPrevConfirm[i] = g_menuPrevBack[i] = false;
      continue;
    }
    const XINPUT_GAMEPAD &gp = state.Gamepad;

    bool cup = (gp.wButtons & XINPUT_GAMEPAD_DPAD_UP) != 0 ||
               gp.sThumbLY > XINPUT_THUMB_DEADZONE;
    bool cdown = (gp.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) != 0 ||
                 gp.sThumbLY < -XINPUT_THUMB_DEADZONE;
    bool cleft = (gp.wButtons & XINPUT_GAMEPAD_DPAD_LEFT) != 0 ||
                 gp.sThumbLX < -XINPUT_THUMB_DEADZONE;
    bool cright = (gp.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) != 0 ||
                  gp.sThumbLX > XINPUT_THUMB_DEADZONE;
    bool cconfirm = (gp.wButtons & XINPUT_GAMEPAD_A) != 0;
    bool cback = (gp.wButtons & XINPUT_GAMEPAD_B) != 0;

    if (cup && !g_menuPrevUp[i])
      up = true;
    if (cdown && !g_menuPrevDown[i])
      down = true;
    if (cleft && !g_menuPrevLeft[i])
      left = true;
    if (cright && !g_menuPrevRight[i])
      right = true;
    if (cconfirm && !g_menuPrevConfirm[i])
      confirm = true;
    if (cback && !g_menuPrevBack[i])
      back = true;

    g_menuPrevUp[i] = cup;
    g_menuPrevDown[i] = cdown;
    g_menuPrevLeft[i] = cleft;
    g_menuPrevRight[i] = cright;
    g_menuPrevConfirm[i] = cconfirm;
    g_menuPrevBack[i] = cback;
  }
}

int xinputFirstPressedSlot(void) {
  if (!g_initialized)
    return -1;
  for (int i = 0; i < XINPUT_SLOTS; i++) {
    XINPUT_STATE state;
    if (g_XInputGetState((DWORD)i, &state) != ERROR_SUCCESS) {
      g_prevButtons[i] = 0;
      g_prevRT[i] = false;
      continue;
    }
    WORD cur = state.Gamepad.wButtons & ~XINPUT_GAMEPAD_START;
    WORD pressedNow = cur & ~g_prevButtons[i];
    /* Treat right trigger as a "button" for binding too (RT = hit). */
    bool rtPressed = state.Gamepad.bRightTrigger > XINPUT_TRIGGER_THRESHOLD;
    bool rtEdge = rtPressed && !g_prevRT[i];
    g_prevButtons[i] = cur;
    g_prevRT[i] = rtPressed;
    if (pressedNow || rtEdge)
      return i;
  }
  return -1;
}

#endif /* WIN32 */
