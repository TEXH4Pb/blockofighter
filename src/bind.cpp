#include "main.h"

#include <SDL.h>

#include "3dutils.h"
#include "audio.h"
#include "font.h"
#include "glapi.h"
#include "run.h"
#include "menu.h"
#include "fight.h"
#include "xinput.h"

#define BIND_P1 0
#define BIND_P2 1
#define BIND_FADEOUT 2

#define BIND_FADE_LENGTH 60

static int bindstate;
static int bindfade;
static bool bindPressed; /* keyboard edge-detect for Enter/Escape */

extern Sound *selectsound; /* defined in menu.cpp */

void startBind(void) {
  bindstate = BIND_P1;
  bindfade = 0;
  bindPressed = false;
  player1PadSlot = -1;
  player2PadSlot = -1;
  /* Prime edge-detect so a controller button already held doesn't count. */
  xinputFirstPressedSlot();
}

static void advanceToP2(void) {
  bindstate = BIND_P2;
  bindPressed = false;
  xinputFirstPressedSlot();
}

void calculateBind(int framecount) {
  int startSlot = xinputStartEdgeAny();
  switch (bindstate) {
  case BIND_P1: {
    if (keys[SDLK_RETURN]) {
      if (!bindPressed) {
        player1PadSlot = -1;
        selectsound->play();
        bindPressed = true;
        advanceToP2();
        return;
      }
    }
    if (keys[SDLK_ESCAPE] || startSlot >= 0) {
      if (!bindPressed) {
        bindPressed = true;
        menuRestart();
        changeGameMode(MENUMODE);
        return;
      }
    }
    int s = xinputFirstPressedSlot();
    if (s >= 0) {
      player1PadSlot = s;
      selectsound->play();
      advanceToP2();
      return;
    }
    if (!keys[SDLK_RETURN] && !keys[SDLK_ESCAPE])
      bindPressed = false;
    break;
  }
  case BIND_P2: {
    if (keys[SDLK_RETURN]) {
      if (!bindPressed) {
        player2PadSlot = -1;
        selectsound->play();
        bindPressed = true;
        bindstate = BIND_FADEOUT;
        return;
      }
    }
    if (keys[SDLK_ESCAPE] || startSlot >= 0) {
      if (!bindPressed) {
        bindPressed = true;
        menuRestart();
        changeGameMode(MENUMODE);
        return;
      }
    }
    int s = xinputFirstPressedSlot();
    if (s >= 0 && s != player1PadSlot) {
      player2PadSlot = s;
      selectsound->play();
      bindstate = BIND_FADEOUT;
      return;
    }
    if (!keys[SDLK_RETURN] && !keys[SDLK_ESCAPE])
      bindPressed = false;
    break;
  }
  case BIND_FADEOUT: {
    bindfade++;
    if (bindfade >= BIND_FADE_LENGTH) {
      changeGameMode(FIGHTMODE);
      startFight();
    }
    break;
  }
  }
}

void drawBind(int framecount) {
  enable2D();

  glDisable(GL_TEXTURE_2D);
  glDisable(GL_LIGHTING);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

  glColor4f(0, 0, 0, 0.8);
  glBegin(GL_QUADS);
  glVertex2f(0, 0);
  glVertex2f(1, 0);
  glVertex2f(1, 1);
  glVertex2f(0, 1);
  glEnd();

  glColor3f(1, 1, 1);
  glEnable(GL_TEXTURE_2D);

  if (bindstate == BIND_P1) {
    print(0.1, 0.45, "Player 1", 0.1);
    print(0.1, 0.55, "press any button on your controller", 0.05);
    print(0.1, 0.62, "Enter = keyboard", 0.05);
    print(0.1, 0.72, "Esc = back to menu", 0.04);
  } else if (bindstate == BIND_P2) {
    print(0.1, 0.45, "Player 2", 0.1);
    print(0.1, 0.55, "press any button on your controller", 0.05);
    print(0.1, 0.62, "Enter = keyboard", 0.05);
    print(0.1, 0.72, "Esc = back to menu", 0.04);
  }

  /* Fade overlay */
  float fade = -1;
  if (bindstate == BIND_FADEOUT)
    fade = (float)bindfade / BIND_FADE_LENGTH;
  if (fade != -1) {
    glDisable(GL_TEXTURE_2D);
    glColor4f(0, 0, 0, fade);
    glBegin(GL_QUADS);
    glVertex2f(0, 0);
    glVertex2f(1, 0);
    glVertex2f(1, 1);
    glVertex2f(0, 1);
    glEnd();
  }

  disable2D();
}
