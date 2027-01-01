#include "app.h"
#include "route.h"
#include "ui.h"
#include "states.h"
#include "wifi.h"
#include "gps.h"
#include "[OBSOLETE]wifi_screen.h"	//until its code is moved to screen_sub, touch and states

#define UDPSIZE sizeof(GpsPacket)
#define HELLO_PERIOD 180	//frames, 3 s

static GpsPacket packet;	//last position received

//Talks to the phone, only once we are connected
//TO REMIND MYSELF, explain that here an ACK its not really needed as you can just use the new position. it'd be useful if we were to send the tiles via wifi
static void updatePosition()
{
	static int frame = 0;
	char dataBuffer[UDPSIZE];

	if(wifiScreenGetState() != WIFI_SCREEN_GPS)
		return;

	/*
	thanks to swiWaitForVBlank() I can have a counter of 3s here considering that one loop lasts 1/60s
	Im not using a timer bcs it doesnt need to be time accurate and its lower priority, it cant interrupt other parts of the program

	Why I need the HELLO: the phone doesn't know my IP and port, so it can't send anything until I talk first.
	/I send it in broadcast (I don't know the phone's IP either), and the phone reads my address from the packet and starts streaming to it
	I repeat it because UDP can lose packets (even the first HELLO), and because the phone drops me after 30s without hearing from me
	*/
	if(frame % HELLO_PERIOD == 0)
		sendData("HELLO", 5);
	++frame;

	//I can still pass it as dataBuffer, without &, because an array converts to the address of its first element by itself
	if(getGPSData(&packet, dataBuffer, UDPSIZE) == 2)
		printGPSData(&packet);
}

void appInit()
{
	uiInit();
	statesInit();
	//wifiScreenInit();
}

void appUpdate()
{
	uiReadInput();
	//wifiScreenUpdate();
	updatePosition();
	statesUpdate();
	uiDraw();
}
