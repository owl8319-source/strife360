// Strife 360: what the port adds to Strife's game code (strife360.c).

#ifndef STRIFE360_H
#define STRIFE360_H

#include "d_event.h"
#include "doomtype.h"

// The Xbox 360 layer's questions (xenon/i_joystick.c).
boolean S360_MenuUp(void);
void S360_SystemUIOpened(void);

// Text in the small font that never starts a new line near the right edge, unlike M_WriteText.
int S360_TextWidth(const char *text);
void S360_DrawText(int x, int y, const char *text);

// The port's version on the title screen (d_main.c, D_PageDrawer).
void S360_DrawVersion(void);

// The INFO controls page (m_menu.c, Read This).
void S360_DrawControlsPage(void);

// Autosave on each new map (g_game.c), when strife360_autosave is on (Options > 360 Settings).
extern int strife360_autosave;
void M_S360AutoSave(void);

// The low-health heartbeat on the controller (p_user.c), once a tic.
void S360_Heartbeat(int health);

// The weapon wheel, the quick inventory and the objective log's button (d_main.c, before the menu); their overlays
// (d_main.c, after the view). g_game.c sends the wheel's weapon and the quick inventory's use.
boolean S360_Responder(event_t *ev);
void S360_Drawer(void);
extern boolean S360_WheelOpen;
extern boolean S360_QuickInventoryOpen;
extern int s360_weapon_slot;
extern boolean s360_use_item;

// The objective log (strife360.c): reset as a game starts or loads (m_menu.c, g_game.c), kept up to date once a tic
// (p_user.c), shown by m_menu.c's Objective Log page.
void S360_ObjectiveLogReset(void);
void S360_ObjectiveTicker(void);
int S360_ObjectiveCount(void);
const char *S360_Objective(int n);
void M_S360OpenObjectiveLog(void);

// The developer cheat menu (d_main.c): LB + RB + Back, held about a second in a level.
extern boolean DM_Active;
boolean DM_Responder(event_t *event);
void DM_Drawer(void);

#endif
