#ifndef STATES_H
#define STATES_H

//The state machines of drawIO/ndsFSM.drawio: current states and transitions

typedef enum {
	TOP_SHOWCASE,
	TOP_PATH,
	TOP_NAVIGATION,
	TOP_ARRIVED
} TopState;

typedef enum {
	BOTTOM_MENU,
	BOTTOM_WIFI,
	BOTTOM_LOCATION,
	BOTTOM_NAV_PANEL
} BottomState;

typedef enum {
	CAMERA_LOCKED,	//follows the user
	CAMERA_FREE
} CameraState;

//Sets the first state of each FSM
void statesInit();
//Runs the FSMs once, after the input is read and before drawing
void statesUpdate();

//Getters of the current states
TopState statesGetTop();
BottomState statesGetBottom();
CameraState statesGetCamera();

//Setters of the current states
void statesSetTop(TopState next);
void statesSetBottom(BottomState next);
void statesSetCamera(CameraState next);

#endif // STATES_H
