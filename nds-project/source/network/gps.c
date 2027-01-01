#include <stdio.h>
#include <string.h>
#include "gps.h"

//Receives one UDP message into data_buff and, if it is a valid GPS packet, copies it into packet
//Returns 1 if packet was filled, 0 if there was nothing (or nothing valid) to read
int getGPSData(GpsPacket* packet, char* data_buff, int bytes){
    //receiveData returns the number of bytes received, or <= 0 if nothing arrived
    int received = receiveData(data_buff, bytes);
    if(received != sizeof(GpsPacket)) return 0; //datasize of the packet different than expected 40bytes

    //Is it our packet? The first 4 bytes must be "EPOS"
    if(memcmp(data_buff, "EPOS", 4) != 0) return 1; //we shouldnt have received this packet

    //The bytes are in the same order as the struct fields, so one copy fills them all
    memcpy(packet, data_buff, sizeof(GpsPacket));
    return 2; //everything good
}



//Prints the values of the packet, always at the same place on the screen
//"\x1b[row;colH" moves the cursor, %-10 pads with spaces to erase the previous value
void printGPSData(const GpsPacket* packet){

    printf("\x1b[4;0HSeq:      %-10lu", packet->seq);
    printf("\x1b[5;0HFlags:    %-10u", packet->flags);

    //Bit 1: there is a position
    if(packet->flags & 1){
        printf("\x1b[7;0HEast:     %-10ld m", packet->east_cm / 100);
        printf("\x1b[8;0HNorth:    %-10ld m", packet->north_cm / 100);
        printf("\x1b[9;0HAccuracy: %-10lu m", packet->accuracy_cm / 100);
        printf("\x1b[10;0HGPS alt:  %-10ld m", packet->gps_alt_cm / 100);
        printf("\x1b[11;0HAge:      %-10u s", packet->age_ds / 10);
    } else {
        printf("\x1b[7;0HNo position yet       ");
    }

    //Bit 4: there is a pressure reading
    if(packet->flags & 4){
        printf("\x1b[13;0HPressure: %-10lu Pa", packet->pressure_pa);
        printf("\x1b[14;0HBaro alt: %-10ld m", packet->baro_alt_cm / 100);
    } else {
        printf("\x1b[13;0HNo pressure            ");
    }

    //Bit 8: the floor is known
    if(packet->flags & 8) printf("\x1b[16;0HFloor:    %-10d", packet->floor);
    else                  printf("\x1b[16;0HFloor:    %-10s", "unknown");
}
