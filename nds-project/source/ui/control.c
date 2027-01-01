#include "control.h"
#include "keys.h"
#include "touch.h"

void controlInit()
{
	keysInit();
	touchInputInit();
}

void controlUpdate()
{
	keysUpdate();
	touchInputUpdate();
}
