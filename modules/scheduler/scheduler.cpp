#include "scheduler.h"

void Scheduler::_bind_methods() {
	ClassDB::bind_static_method(
		"Scheduler",
		D_METHOD("add_event", "net_time_ms", "event"),
		&Scheduler::add_event
	);
	ClassDB::bind_static_method(
		"Scheduler",
		D_METHOD("remove_event", "event_index", "fire_callable"),
		&Scheduler::remove_event
	);
}

void Scheduler::update(uint16_t current_net_time_ms) {
	uint32_t delta_ms {
		(current_net_time_ms + MAX_MS - last_net_time_ms) % MAX_MS
	};
	for (uint32_t i{ 0 }; i < delta_ms; ++i) {
		uint32_t ms{ (last_net_time_ms + i) % MAX_MS };
		int64_t event_index{ event_ms_bucket_heads[ms] };

		while (event_index != -1) {
			Event* event{ &event_pool[event_index] };
			event->callable->call();
			free_event(event_index, event);
			event_index = event->next_event_i;
		}
	}

	last_net_time_ms = current_net_time_ms;
}

void Scheduler::free_event(int event_index, Event* event) {
	event->callable = Callable();
	event->next_event_i = free_head;
	free_head = event_index;
}

int Scheduler::add_event(uint16_t net_time_ms, Ref<Callable> callable) {
	if (NetTime.has_passed(net_time_ms)) {
		callable->call();
		return -1;
	};

	if (free_head != -1) {
		int32_t i = free_head;
		free_head = event_pool[i].next_event_i;
		return i;
	}
	event_pool.emplace_back();
	return event_pool.size() - 1;
}

void Scheduler::remove_event(int event_index, bool fire_callable) {
	Event* event{ &event_pool[event_index] };
	if (fire_callable) { event->callable->call(); }
	free_event(event_index, event);
}

void Scheduler::update_event_time(int event_index, uint16_t net_time_ms) {
	if (NetTime.has_passed(net_time_ms)) {
		remove_event(event_index, true);
		return;
	};

	Event* event{ &event_pool[event_index] };
	

	// probably faster to walk than doubly linking the list considering
	// tiny bucket size and ratio of update calls to event creations
	uint32_t head_event_index{ event_ms_bucket_heads[net_time_ms] };
	Event* candidate{ &event_pool[head_event_index] };
	while (candidate->next_event_i != event->next_event_i && candidate

}
