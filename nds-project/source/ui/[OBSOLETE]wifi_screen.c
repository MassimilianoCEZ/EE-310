#include <nds.h>
#include <stdio.h>
#include "[OBSOLETE]wifi_screen.h"
#include "wifi.h"

//Layout of the network list
//The console has 24 text rows of 8 pixels: 1 title + 7 APs of 3 rows each
#define ROW_HEIGHT 8		//pixels in one text row
#define LIST_ROW 1			//first row of the list
#define ROWS_PER_AP 3		//3 rows = 24 pixels, big enough to touch
#define MAX_SHOWN_APS 7		//only the first 7 networks found fit on the screen

//Value returned by readListTouch when no AP is touched
#define TOUCH_NONE -1

//Memory of the FSM
static WifiScreenState state;
static int chosen_ap;					//index of the network touched
static const char* error_message = "";	//what the error page shows


//Drawing and touch

//Draws the network list
static void drawList()
{
	consoleClear();
	printf("\x1b[0;0HTouch a network (%d found)", getAPCount());

	for(int i = 0; i < getAPCount() && i < MAX_SHOWN_APS; i++)
	{
		const Wifi_AccessPoint* ap = getAP(i);
		int row = LIST_ROW + i * ROWS_PER_AP;
		//%.30s cuts the long names, otherwise they would wrap on the next row
		printf("\x1b[%d;1H%.30s", row, ap->ssid);
		printf("\x1b[%d;1H%s", row + 1, isOpenAP(ap) ? "open" : "locked, can't connect");
		printf("\x1b[%d;0H-------------------------------", row + 2);
	}
}

//True only in the frame where the pen goes down, so one touch counts once
static bool screenTouched()
{
	return (keysDown() & KEY_TOUCH) != 0;
}

//Returns the index of the AP touched, or TOUCH_NONE
static int readListTouch()
{
	if(!screenTouched())
		return TOUCH_NONE;

	touchPosition touch;
	touchRead(&touch);
	int row = touch.py / ROW_HEIGHT;	//from pixels to text row

	if(row < LIST_ROW)
		return TOUCH_NONE;

	int i = (row - LIST_ROW) / ROWS_PER_AP;
	//The rows below the last network shown must not select a hidden one
	return (i < getAPCount() && i < MAX_SHOWN_APS) ? i : TOUCH_NONE;
}


//FSM

//Changes page. What a page does only once, when it opens, goes here
static void changeState(WifiScreenState next)
{
	state = next;
	consoleClear();

	switch(state)
	{
	case WIFI_SCREEN_LIST:
		startScan();
		drawList();
		break;

	case WIFI_SCREEN_CONNECTING:
		printf("Connecting to %.17s\n", getAP(chosen_ap)->ssid);
		connectToAP(chosen_ap);
		break;

	case WIFI_SCREEN_GPS:
		//Only the title, printGPSData draws the rest from row 4
		printf("Connected to %.18s\n", getAP(chosen_ap)->ssid);
		break;

	case WIFI_SCREEN_ERROR:
		printf("%s\n\nTouch the screen to try again", error_message);
		break;
	}
}

static void showError(const char* message)
{
	error_message = message;
	changeState(WIFI_SCREEN_ERROR);
}

static void updateList()
{
	//Read the touch before updating, so it matches what is on the screen
	int touched = readListTouch();
	bool redraw = updateAPList();

	if(touched != TOUCH_NONE && isOpenAP(getAP(touched)))
	{
		chosen_ap = touched;
		changeState(WIFI_SCREEN_CONNECTING);
		return;		//the list is not on the screen anymore, don't redraw it
	}

	//Redraw only if something changed, otherwise the screen flickers
	if(redraw)
		drawList();
}

static void updateConnecting()
{
	switch(getConnectionStatus())
	{
	case CONNECTION_OK:
		if(openSocket())
			changeState(WIFI_SCREEN_GPS);
		else
			showError("Socket Failed!");
		break;

	case CONNECTION_FAILED:
		showError("Wifi Failed!");
		break;

	case CONNECTION_WAITING:
		break;		//check again in the next frame
	}
}

void wifiScreenInit()
{
	consoleDemoInit();

	if(initWiFi())
		changeState(WIFI_SCREEN_LIST);
	else
		showError("Wifi Failed!");
}

//What a page does in every frame goes here
void wifiScreenUpdate()
{
	scanKeys();

	switch(state)
	{
	case WIFI_SCREEN_LIST:
		updateList();
		break;

	case WIFI_SCREEN_CONNECTING:
		updateConnecting();
		break;

	case WIFI_SCREEN_GPS:
		break;		//the main loop receives and prints the data

	case WIFI_SCREEN_ERROR:
		if(screenTouched())
		{
			if(initWiFi())
				changeState(WIFI_SCREEN_LIST);
			else
				showError("Wifi Failed!");
		}
		break;
	}
}

WifiScreenState wifiScreenGetState()
{
	return state;
}
