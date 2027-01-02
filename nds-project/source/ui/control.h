#ifndef CONTROL_H
#define CONTROL_H

//Input: joins the keys and the touch screen

//What the user wants to do on each screen
typedef enum {
	BOTTOM_NOTHING,
	BOTTOM_BACK,	//the page it goes to depends on the current one
	OPEN_MENU,
	CHOOSE_LOCATION,
	OPEN_NAV_PANEL,
	OPEN_WIFI_MENU
} BottomAction;

typedef enum {
	TOP_NOTHING,
	START_NAVIGATION,
	TOP_BACK,
	QUIT_NAVIGATION
} TopAction;

typedef enum {
	CAMERA_NOTHING,
	LOCK_CAMERA		//L + R
} CameraAction;

void controlInit();
//Once per frame
void controlUpdate();

//What the user wants to do in this frame
BottomAction controlGetBottom();
TopAction controlGetTop();
CameraAction controlGetCamera();

//Camera movement: -1, 0 or 1
int controlGetMoveX();	//-1 left, 1 right
int controlGetMoveY();	//-1 up, 1 down
int controlGetZoom();	//-1 out, 1 in

#endif // CONTROL_H
