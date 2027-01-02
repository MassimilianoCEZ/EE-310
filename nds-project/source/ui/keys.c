#include "keys.h"

static uint32 key_down;
static uint32 key_held;

void keysUpdate()
{
	//Only once per frame in the whole program, a second call makes keysDown() miss presses
	//(wifiScreenUpdate() calls it too, remove it there before turning that code back on)
	scanKeys();
	key_down = keysDown();
	key_held = keysHeld();
}

uint32 keysGetDown()
{
	return key_down;
}

uint32 keysGetHeld()
{
	return key_held;
}
