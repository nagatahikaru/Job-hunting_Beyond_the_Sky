#include "stdafx.h"
#include "RainState.h"

void RainState::Update(float dt)
{
	const float diff = target - current;
	const float step = CHANGE_SPEED * dt;
	if (diff > step)       current += step;
	else if (diff < -step) current -= step;
	else                   current = target;
}
