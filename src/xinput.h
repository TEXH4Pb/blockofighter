#ifndef __XINPUT_H_INCLUDED__
#define __XINPUT_H_INCLUDED__

#ifdef WIN32

/* Thin Win32 XInput layer (dynamically loaded xinput9_1_0.dll).
   On non-Win32 platforms the whole module compiles to no-op stubs. */

bool xinputInit(void);
void xinputShutdown(void);
bool xinputIsAvailable(void);
bool xinputIsConnected(int slot);
int  xinputFirstPressedSlot(void);

bool xinputPoll(int slot, bool &forward, bool &backward, bool &left, bool &right,
                bool &jump, bool &hit);

/* Menu navigation, aggregated across all connected gamepads. Each output is a
   one-frame edge pulse (true only on the frame the action is newly pressed).
   up/down/left/right come from D-pad and the left thumb stick; confirm = A,
   back = B. */
void xinputPollMenuEdge(bool &up, bool &down, bool &left, bool &right,
                        bool &confirm, bool &back);

/* Edge-detected "system" buttons, scanned across all slots. Each returns the
   index of a slot where the button was newly pressed this frame, or -1. Callers
   check the result against the bound player slots as needed. */
int xinputStartEdgeAny(void);
int xinputAEdgeAny(void);

#else

inline bool xinputInit(void) { return false; }
inline void xinputShutdown(void) {}
inline bool xinputIsAvailable(void) { return false; }
inline bool xinputIsConnected(int) { return false; }
inline int  xinputFirstPressedSlot(void) { return -1; }
inline bool xinputPoll(int, bool &, bool &, bool &, bool &, bool &, bool &) {
  return false;
}
inline void xinputPollMenuEdge(bool &up, bool &down, bool &left, bool &right,
                               bool &confirm, bool &back) {
  up = down = left = right = confirm = back = false;
}
inline int xinputStartEdgeAny(void) { return -1; }
inline int xinputAEdgeAny(void) { return -1; }

#endif

#endif
