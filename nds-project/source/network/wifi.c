#include <string.h>
#include "wifi.h"

//Socket port
#define LOCAL_PORT 8888
#define OUT_PORT 5005

//Socket i/o configuration8888
struct sockaddr_in sa_out, sa_in;
int socket_id;

// Flags indicating whether the WiFi or the
// socket has been initialized

bool socket_opened = false;
bool WiFi_initialized = false;

//Access points
#define MAX_APS 32

//The networks found so far. New ones are only added at the end, so the index of a network never changes during a scan
static Wifi_AccessPoint ap_list[MAX_APS];
static int ap_count = 0;





//getter because ap_coutn is static and code outisde wifi.c cant modify it
int getAPCount()
{
	return ap_count;
}
//getter of the AP based on index
const Wifi_AccessPoint* getAP(int index)
{
	return &ap_list[index];
}
//getter of the status
ConnectionStatus getConnectionStatus()
{
	switch(Wifi_AssocStatus())
	{
	case ASSOCSTATUS_ASSOCIATED:
		WiFi_initialized = true;
		return CONNECTION_OK;
	case ASSOCSTATUS_CANNOTCONNECT:
		return CONNECTION_FAILED;
	default:
		return CONNECTION_WAITING;	//searching, authenticating, waiting for the IP...
	}
}





//Turns the Wi-Fi on. Returns 1 if it is ready, 0 if it failed
int initWiFi()
{
	//Must be done only once, even if we come back to the list later
	static bool ready = false;

	//Initialize --WI-FI by default (without WFC)
	if(!ready)
		ready = Wifi_InitDefault(false);
	return ready;
}

//Empties the list and looks for networks. updateAPList then fills it
void startScan()
{
	ap_count = 0;
	disconnectFromWiFi();	//does nothing if we are not connected

	//Set scan mode to find APs
	Wifi_ScanMode();
}

//We connect without a password, so only open networks can be used
bool isOpenAP(const Wifi_AccessPoint* ap)
{
	return (ap->flags & (WFLAG_APDATA_WEP | WFLAG_APDATA_WPA)) == 0;
}

//Position of the SSID in ap_list, or -1 if it is not there
static int findSSID(const char* ssid)
{
	for(int i = 0; i < ap_count; i++)
	{
		//string compare strcmp
		if(strcmp(ssid, ap_list[i].ssid) == 0)
			return i;
	}
	return -1;
}

//Adds the newly found networks to ap_list. Returns true if the list got longer
bool updateAPList()
{
	int old_count = ap_count;
	int visible = Wifi_GetNumAP();

	for(int i = 0; i < visible; i++)
	{
		Wifi_AccessPoint ap;
		if(Wifi_GetAPData(i, &ap) != WIFI_RETURN_OK)
			continue;
		ap.ssid[32] = '\0';		//the library doesn't guarantee the terminator

		if(ap.ssid[0] == '\0')
			continue;			//hidden network, no name to show

		int known = findSSID(ap.ssid);
		if(known >= 0)
		{
			//Same name from several antennas (like on campus): one row, keep the strongest
			if(ap.rssi > ap_list[known].rssi && isOpenAP(&ap) == isOpenAP(&ap_list[known]))
				ap_list[known] = ap;
		}
		else if(ap_count < MAX_APS)
		{
			ap_list[ap_count++] = ap;
		}
	}
	return ap_count > old_count;
}

//Starts the connection and returns immediately, getConnectionStatus tells how it goes
void connectToAP(int index)
{
	//Select only the one you touched
	Wifi_AccessPoint ap = ap_list[index];

	//Use DHCP to get an IP on the network and conect to the AP
	Wifi_SetIP(0,0,0,0,0);
	Wifi_ConnectAP(&ap, WEPMODE_NONE, 0, 0); //< connects to the AP
}







int openSocket()
{
	//If socket already opened return 0 (error)
 	if(socket_opened == true)
		return 0;
	//Opens an anonymous socket with a given type (UDP recommended) in the given domain (only IPv4 available for NDS) using the proper protocol (0 always in the NDS case). It returns the socket id.
 	socket_id = socket(AF_INET,SOCK_DGRAM,0);  

 	//Configure receiving side
	//this is for me as reference to understand the code underneath 
	/*
		struct sockaddr_in {
			unsigned short		sin_family;
			unsigned short		sin_port;
			struct in_addr		sin_addr;
			unsigned char		sin_zero[8];
		};
	*/


 	sa_in.sin_family = AF_INET; 			//Type of address, IPv4
	sa_in.sin_port = htons(LOCAL_PORT); 	//set input port, htons swapts the 2 bytes because NDS little-endian and netwrok protocol big-endian
	sa_in.sin_addr.s_addr = INADDR_ANY; 	//DHCP assigns it at connection time, and it could be 192.168.1.42 today and 192.168.1.57 tomorrow. Basically here is saying use whatever IP I have assigned thsi run
	//Bind the socket
	if(bind(socket_id, (struct sockaddr*)&sa_in, sizeof(sa_in)) < 0)
		return 0; //Error binding the socket

	//Configure sending side

	sa_out.sin_family = AF_INET;			//Type of address (Inet), IPv4
	sa_out.sin_port = htons(OUT_PORT);		//set output port (same as input)

	//Retrieve network parameters to obtain the broadcast address
	struct in_addr gateway, snmask, dns1, dns2;
	//gateway	The router's IP, the way out to the internet
	//snmask	Subnet mask: which part of the IP identifies the network
	//dns1	Server that translates names (google.com) into IPs	//dns2	Backup in case dns1 doesn't answer
	Wifi_GetIPInfo(&gateway, &snmask, &dns1, &dns2);
	unsigned long ip = Wifi_GetIP();
	unsigned long mask = snmask.s_addr;

	//Calculate broadcast address
	// IP AND MASK operation, The network part therefore survives, while the device part (15) becomes 0. The result is the name of the network itself, not of any device
	// the last byte identifies the device, that's why you can ahve up to 256 devices (actually 254 as 2 are reserved)
	unsigned long broadcast_addr = ip | ~mask;

	//Destination address (broadcast)
	sa_out.sin_addr.s_addr = broadcast_addr;

	//Set socket to be non-blocking
	char nonblock = 1;
	ioctl(socket_id, FIONBIO, &nonblock);

	//Return successful flag
	socket_opened = 1;
	return socket_opened;
}

void closeSocket()
{
	//If socket not opened, nothing to do
	if(socket_opened == false)
		return;

	//Shutdown and close the socket in both directions
	shutdown(socket_id, SHUT_RDWR);
	closesocket(socket_id);
	socket_opened = false;
}

void disconnectFromWiFi()
{
	//If Wi-Fi not connected, nothing to do
	if(WiFi_initialized == false)
		return;

	//Disconnect from the access point
	Wifi_DisconnectAP();
	WiFi_initialized = false;
}

int sendData(char* data_buff, int bytes)
{
	//If no socket is opened return (error)
	if(socket_opened == false)
		return -1;

	//Send the data
	sendto(	socket_id,		//Socket id
			data_buff,	//buffer of data
			bytes,		//Bytes to send
			0,			//Flags (none)
			(struct sockaddr *)&sa_out,	//Output side of the socket
			sizeof(sa_out));				//Size of the structure

	//Return always true
	return 1;
}

int receiveData(char* data_buff, int bytes)
{
	int received_bytes;
	int info_size = sizeof(sa_in);

	//If no socket is opened, return (error)
	if(socket_opened == false)
		return -1;

	//Try to receive the data
	received_bytes = recvfrom(
			socket_id,		//Socket id
			data_buff,	//Buffer where to put the data
			bytes, 		//Bytes to receive (at most)
			~MSG_PEEK,	//Returned data is marked as read
			(struct sockaddr *)&sa_in, 	//Sender information
			&info_size); 					//Sender info size

	//Discard data sent by ourselves
	if(sa_in.sin_addr.s_addr == Wifi_GetIP())
		return 0;

	//Return the amount of received bytes
	return received_bytes;
}
