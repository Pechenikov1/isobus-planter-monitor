#include "app_events.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

namespace app_events
{
	namespace
	{
		QueueHandle_t queue = nullptr;
	}

	void init()
	{
		if (nullptr == queue)
		{
			queue = xQueueCreate(48, sizeof(Event));
		}
	}

	bool post(const Event &event)
	{
		return (nullptr != queue) && (pdTRUE == xQueueSend(queue, &event, 0));
	}

	bool receive(Event &event)
	{
		return (nullptr != queue) && (pdTRUE == xQueueReceive(queue, &event, 0));
	}
} // namespace app_events
