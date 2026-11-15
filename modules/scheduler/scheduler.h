#pragma once

#include "core/object/ref_counted.h"
#include <array>
#include <vector>

class Scheduler : public RefCounted {
	GDCLASS(Scheduler, RefCounted);

private:
	struct Event {
		Ref<Callable> callable;
		uint32_t next_event_i{ -1 };
	};

private:
	static constexpr int MAX_MS { 65536 }; // two bytes
	inline static int last_net_time_ms{ -1 };
	inline static std::array<uint32_t, MAX_MS> event_ms_bucket_heads{}; 
	inline static std::vector<Event> event_pool;
	inline static int32_t free_head{ -1 };

protected:
	static void _bind_methods();

public:
	Scheduler() { event_pool.resize(50000); }

	static void update(uint16_t current_net_time_ms);
	static int add_event(uint16_t net_time_ms, Ref<Callable> event);

	static void free_event(int event_index, Event* event);
	static void remove_event(int event_index, bool call_event);
	static void update_event_time(int event_index, uint16_t net_time_ms);
};
