#ifndef APP_H
#define APP_H

//Top level of the program. main.c only talks to this file

//Call it once, before the main loop
void appInit();
//Call it once per frame, it must never block
void appUpdate();

#endif // APP_H
