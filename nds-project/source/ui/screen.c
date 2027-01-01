#include "screen.h"
#include "screen_main.h"
#include "screen_sub.h"

void screenInit()
{
	screenMainInit();
	screenSubInit();
}

void screenUpdate()
{
	screenMainUpdate();
	screenSubUpdate();
}
