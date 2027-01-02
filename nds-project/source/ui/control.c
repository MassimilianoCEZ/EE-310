#include "control.h"
#include "keys.h"
#include "touchscreen.h"

static BottomAction bottom_action;
static TopAction top_action;
static CameraAction camera_action;
static int move_x;
static int move_y;
static int zoom;

void controlInit()
{
	//Nothing to do, libnds sets up the keys and the touch screen
}

void controlUpdate()
{
	keysUpdate();
	touchscreenUpdate();
}

BottomAction controlGetBottom()
{
	return bottom_action;
}

TopAction controlGetTop()
{
	return top_action;
}

CameraAction controlGetCamera()
{
	return camera_action;
}

int controlGetMoveX()
{
	return move_x;
}

int controlGetMoveY()
{
	return move_y;
}

int controlGetZoom()
{
	return zoom;
}
