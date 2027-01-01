#include "ui.h"
#include "control.h"
#include "screen.h"
#include "sound.h"

void uiInit()
{
	controlInit();
	screenInit();
	soundInit();
}

void uiReadInput()
{
	controlUpdate();
}

void uiDraw()
{
	screenUpdate();
}
