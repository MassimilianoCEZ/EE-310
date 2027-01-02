#ifndef TOUCHSCREEN_H
#define TOUCHSCREEN_H

//Touch screen

//Once per frame, after keysUpdate
void touchscreenUpdate();

//Pixel touched: X from 0 to 255, Y from 0 to 191. 
// Both are 0 when the screen is not touched, so I should check KEY_IS_DOWN(KEY_TOUCH) first
int touchscreenGetX();
int touchscreenGetY();

#endif // TOUCHSCREEN_H
