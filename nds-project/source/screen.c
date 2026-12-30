#include <nds.h>
#include <stdio.h>
#include "screen.h"
#include "wifi.h"

//Layout of the network list
//The console has 24 text rows of 8 pixels: 1 title + 7 APs of 3 rows each + 2 for the "next page" button
#define ROW_HEIGHT 8		//pixels in one text row
#define LIST_ROW 1			//first row of the list
#define ROWS_PER_AP 3		//3 rows = 24 pixels, big enough to touch
#define APS_PER_PAGE 7
#define NEXT_ROW 22			//first row of the "next page" button

//Values returned by readListTouch when no AP is touched
#define TOUCH_NONE -1
#define TOUCH_NEXT -2

//Memory of the FSM
static ScreenState state;
static int list_page;					//page of the network list
static int chosen_ap;					//index of the network touched
static const char* error_message = "";	//what the error page shows


//Drawing and touch

//Draws one page of the network list
static void drawList()
{
	consoleClear();
	printf("\x1b[0;0HTouch a network (%d found)", getAPCount());

	for(int slot = 0; slot < APS_PER_PAGE; slot++)
	{
		int i = list_page * APS_PER_PAGE + slot;
		if(i >= getAPCount())
			break;

		const Wifi_AccessPoint* ap = getAP(i);
		int row = LIST_ROW + slot * ROWS_PER_AP;
		//%.30s cuts the long names, otherwise they would wrap on the next row
		printf("\x1b[%d;1H%.30s", row, ap->ssid);
		printf("\x1b[%d;1H%s", row + 1, isOpenAP(ap) ? "open" : "locked, can't connect");
		printf("\x1b[%d;0H-------------------------------", row + 2);
	}

	if(getAPCount() > APS_PER_PAGE)
		printf("\x1b[%d;0H        [ NEXT PAGE ]", NEXT_ROW);
}

//True only in the frame where the pen goes down, so one touch counts once
static bool screenTouched()
{
	return (keysDown() & KEY_TOUCH) != 0;
}

//Returns the index of the AP touched, TOUCH_NEXT or TOUCH_NONE
static int readListTouch()
{
	if(!screenTouched())
		return TOUCH_NONE;

	touchPosition touch;
	touchRead(&touch);
	int row = touch.py / ROW_HEIGHT;	//from pixels to text row

	if(row >= NEXT_ROW)
		return TOUCH_NEXT;
	if(row < LIST_ROW)
		return TOUCH_NONE;

	int i = list_page * APS_PER_PAGE + (row - LIST_ROW) / ROWS_PER_AP;
	return (i < getAPCount()) ? i : TOUCH_NONE;
}


//FSM

//Changes page. What a page does only once, when it opens, goes here
static void changeState(ScreenState next)
{
	state = next;
	consoleClear();

	switch(state)
	{
	case SCREEN_WIFI_LIST:
		list_page = 0;
		startScan();
		drawList();
		break;

	case SCREEN_CONNECTING:
		printf("Connecting to %.17s\n", getAP(chosen_ap)->ssid);
		connectToAP(chosen_ap);
		break;

	case SCREEN_GPS:
		//Only the title, printGPSData draws the rest from row 4
		printf("Connected to %.18s\n", getAP(chosen_ap)->ssid);
		break;

	case SCREEN_ERROR:
		printf("%s\n\nTouch the screen to try again", error_message);
		break;
	}
}

static void showError(const char* message)
{
	error_message = message;
	changeState(SCREEN_ERROR);
}

static void updateList()
{
	//Read the touch before updating, so it matches what is on the screen
	int touched = readListTouch();
	bool redraw = updateAPList();

	if(touched == TOUCH_NEXT)
	{
		list_page++;
		if(list_page * APS_PER_PAGE >= getAPCount())
			list_page = 0;		//after the last page go back to the first
		redraw = true;
	}
	else if(touched >= 0 && isOpenAP(getAP(touched)))
	{
		chosen_ap = touched;
		changeState(SCREEN_CONNECTING);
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
			changeState(SCREEN_GPS);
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

void screenInit()
{
	consoleDemoInit();

	if(initWiFi())
		changeState(SCREEN_WIFI_LIST);
	else
		showError("Wifi Failed!");
}

//What a page does in every frame goes here
void screenUpdate()
{
	scanKeys();

	switch(state)
	{
	case SCREEN_WIFI_LIST:
		updateList();
		break;

	case SCREEN_CONNECTING:
		updateConnecting();
		break;

	case SCREEN_GPS:
		break;		//the main loop receives and prints the data

	case SCREEN_ERROR:
		if(screenTouched())
		{
			if(initWiFi())
				changeState(SCREEN_WIFI_LIST);
			else
				showError("Wifi Failed!");
		}
		break;
	}
}

ScreenState screenGetState()
{
	return state;
}
