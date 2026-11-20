#pragma once

#include "scene/main/node.h"
#include <array>
#include <vector>

class Scheduler : public Node {
	GDCLASS(Scheduler, Node);

private:
	struct Event {
		Callable callable;
		uint16_t net_time_ms{ 0 };
		uint16_t wrapped_count{ 0 };
		int32_t next_i{ -1 };
	};

private:
	static constexpr int MAX_MS { 65536 }; // two bytes
	static constexpr int BASE_POOL_SIZE{ 50000 };
	inline static std::array<int, MAX_MS> bucket_heads_i{}; 
	inline static std::vector<Event> pool;
	inline static int free_head_i{ -1 };
	inline static int last_net_time_ms{ -1 };

private:
	static void grow_pool();
	static constexpr int64_t NULL_ID{ -1 };
	static int64_t create_event_id(int64_t pool_index, int64_t wrapped_count);
	static Event *get_event(int64_t event_id);
	static void free_event(int pool_index, Event* event);
	static void unlink_event(int pool_index);

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	Scheduler();
	static void update(int current_net_time_ms);
	static bool is_event_pending(int64_t event_id);
	static int end_time_ms(int64_t event_id);
	static int ms_until_event(int64_t event_id);
	static int64_t add_event(int net_time_ms, Callable event);
	static void remove_event(int64_t event_id, bool fire_callable = false);
	static int64_t update_event_time(int64_t event_id, int net_time_ms);
};
