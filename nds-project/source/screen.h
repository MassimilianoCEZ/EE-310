#ifndef SCREEN_H
#define SCREEN_H


typedef enum {
	SCREEN_WIFI_LIST,	//list of the networks, touch one to connect
	SCREEN_CONNECTING,	//waiting for the connection
	SCREEN_GPS,			//connected, shows the data of the phone
	SCREEN_ERROR		//something failed, touch to try again
} ScreenState;

//Initializes the console and the Wi-Fi, then shows the first page
void screenInit();
//Runs the FSM once. Call it once per frame, it never blocks. It also calls scanKeys()
void screenUpdate();
//The page shown now
ScreenState screenGetState();

#endif // SCREEN_H
