#ifndef GPS_H
#define GPS_H

#include <nds.h>
#include "wifi.h"

// 40 bytes

/*
    FLAGS:
    1	There is a position
    2	The position is old (20 s or more)
    4	There is a pressure reading
    8	The floor is known
    16	The position comes from GPS (otherwise from the network)
*/

typedef struct {
	char magic[4]; //is this packet mine on the network, our packet start with EPOS
	u16  version, flags; //flag: 
	u32  seq; //is it newer than the last one? Ima skip a value if its outdated like 11 -> 13 -> 12 (skip 12)
	s32  east_cm, north_cm;
	u32  accuracy_cm;
	s32  gps_alt_cm;
	u32  pressure_pa;
	s32  baro_alt_cm;
	s8   floor;
	u8   pad;
	u16  age_ds; //tenths of a second, a packet can be brand new but contain an old position like indoor
} GpsPacket;	

//wrapping data_buff as I dont have acce
int getGPSData(GpsPacket* packet, char* data_buff, int bytes);

//Prints the values of the packet, always at the same place on the screen
void printGPSData(const GpsPacket* packet);

#endif // GPS_H
