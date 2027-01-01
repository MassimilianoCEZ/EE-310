#ifndef WIFI_SCREEN_H
#define WIFI_SCREEN_H


typedef enum {
	WIFI_SCREEN_LIST,	//list of the networks, touch one to connect
	WIFI_SCREEN_CONNECTING,	//waiting for the connection
	WIFI_SCREEN_GPS,			//connected, shows the data of the phone
	WIFI_SCREEN_ERROR		//something failed, touch to try again
} WifiScreenState;

//Initializes the console and the Wi-Fi, then shows the first page
void wifiScreenInit();
//Runs the FSM once. Call it once per frame, it never blocks. It also calls scanKeys()
void wifiScreenUpdate();
//The page shown now
WifiScreenState wifiScreenGetState();

#endif // WIFI_SCREEN_H
