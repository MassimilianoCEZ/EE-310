#include <nds.h>
#include "app.h"

int main(void)
{
	appInit();

	while(1)
	{
		appUpdate();
		swiWaitForVBlank();
	}
}
