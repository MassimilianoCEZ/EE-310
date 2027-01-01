#ifndef WIFI_MINILIB_H
#define WIFI_MINILIB_H

#include <nds.h>
#include <dswifi9.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <sys/socket.h>




typedef enum {
	CONNECTION_WAITING,
	CONNECTION_OK,
	CONNECTION_FAILED
} ConnectionStatus;

//Turns the WiFi on
int initWiFi();
//Empties the list of networks and starts looking for them
void startScan();
//Adds the new networks to the list, returns true if there are any
bool updateAPList();
//Number of networks in the list
int getAPCount();
//One network of the list, index from 0 to getAPCount() - 1
const Wifi_AccessPoint* getAP(int index);
//True if the network has no password
bool isOpenAP(const Wifi_AccessPoint* ap);
//Starts connecting to a network of the list, doesn't wait
void connectToAP(int index);
//Tells how the connection is going, call it once per frame after connectToAP
ConnectionStatus getConnectionStatus();
//Socket initialization
int openSocket();
//Receive data trough the socket
int receiveData(char* data_buff, int bytes);
//Send data through the socket
int sendData(char* data_buff, int bytes);
//Close the Socket
void closeSocket();
//Disconnect the WiFi
void disconnectFromWiFi();


#endif // WIFI_MINILIB_H
