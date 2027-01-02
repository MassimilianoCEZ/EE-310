#ifndef KEYS_H
#define KEYS_H

#include <nds.h>

//Physical buttons

//Once per frame
void keysUpdate();

//Buttons pressed in this frame only
uint32 keysGetDown();
//Buttons pressed now, also if they were already pressed before
uint32 keysGetHeld();

//Easier to read: if(KEY_IS_DOWN(KEY_START)). The names of the buttons come from libnds (KEY_A, KEY_START, KEY_UP...)
#define KEY_IS_DOWN(key)	((keysGetDown() & (key)) != 0)	//just pressed
#define KEY_IS_HELD(key)	((keysGetHeld() & (key)) != 0)	//pressed now

//Any direction of the D-pad
#define KEY_DPAD	(KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT)

#endif // KEYS_H
