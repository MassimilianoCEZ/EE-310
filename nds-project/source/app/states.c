#include "states.h"

//Memory of the FSMs
static TopState top_state;
static BottomState bottom_state;
static CameraState camera_state;

static void updateTop()
{
	//TODO: transitions
	switch(top_state)
	{
	case TOP_SHOWCASE:
		break;

	case TOP_PATH:
		break;

	case TOP_NAVIGATION:
		break;

	case TOP_ARRIVED:
		break;
	}
}

static void updateBottom()
{
	//TODO: transitions
	switch(bottom_state)
	{
	case BOTTOM_MENU:
		break;

	case BOTTOM_WIFI:
		break;

	case BOTTOM_LOCATION:
		break;

	case BOTTOM_NAV_PANEL:
		break;
	}
}

static void updateCamera()
{
	//TODO: transitions
	switch(camera_state)
	{
	case CAMERA_LOCKED:
		break;

	case CAMERA_FREE:
		break;
	}
}

void statesInit()
{
	top_state = TOP_SHOWCASE;
	bottom_state = BOTTOM_MENU;
	camera_state = CAMERA_LOCKED;
}

void statesUpdate()
{
	updateBottom();
	updateTop();
	updateCamera();
}

TopState statesGetTop()
{
	return top_state;
}

void statesSetTop(TopState next)
{
	top_state = next;
}

BottomState statesGetBottom()
{
	return bottom_state;
}

void statesSetBottom(BottomState next)
{
	bottom_state = next;
}

CameraState statesGetCamera()
{
	return camera_state;
}

void statesSetCamera(CameraState next)
{
	camera_state = next;
}
