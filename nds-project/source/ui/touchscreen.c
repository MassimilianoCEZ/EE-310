#include <nds.h>
#include "touchscreen.h"

static touchPosition position;

void touchscreenUpdate()
{
	//Needs scanKeys() first, keysUpdate() already does it
	touchRead(&position);
}

int touchscreenGetX()
{
	return position.px;
}

int touchscreenGetY()
{
	return position.py;
}
