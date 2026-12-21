#include "scheduler.h"
#include "modules/net_time/net_time.h"

Scheduler::Scheduler() {
	ERR_FAIL_COND_MSG(!pool.empty(), "additional scheduler attempted to be initialized");
	grow_pool();
	bucket_heads_i.fill(-1);
}

void Scheduler::_bind_methods() {
	ClassDB::bind_static_method(
		"Scheduler",
		D_METHOD("is_event_pending", "event_id"),
		&Scheduler::is_event_pending
	);
	ClassDB::bind_static_method(
		"Scheduler",
		D_METHOD("end_time_ms", "event_id"),
		&Scheduler::end_time_ms
	);
	ClassDB::bind_static_method(
		"Scheduler",
		D_METHOD("ms_until_event", "event_id"),
		&Scheduler::ms_until_event
	);
	ClassDB::bind_static_method(
		"Scheduler",
		D_METHOD("add_event", "net_time_ms", "callable"),
		&Scheduler::add_event
	);
	ClassDB::bind_static_method(
		"Scheduler",
		D_METHOD("remove_event", "event_id", "fire_callable"),
		&Scheduler::remove_event,
		DEFVAL(false)
	);
	ClassDB::bind_static_method(
		"Scheduler",
		D_METHOD("update_event_time", "event_id", "net_time_ms"),
		&Scheduler::update_event_time
	);
}

void Scheduler::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			set_physics_process_internal(true);
			break;
		}
		case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
			Scheduler::update(NetTime::now());
			break;
		}
	}
}

void Scheduler::grow_pool() {
	int old_size{ static_cast<int>(pool.size()) };
	int new_size{ old_size == 0 ? BASE_POOL_SIZE : static_cast<int>(old_size * 1.25) };
	pool.resize(new_size);

	// chain together in the free pool
	for (int i{ old_size }; i < new_size; ++i) {
		pool[i].next_i = i + 1;
	}

	// set the end of the chain and the new head
	pool[new_size - 1].next_i = -1;
	free_head_i = old_size;
}

int64_t Scheduler::create_event_id(int64_t pool_index, int64_t wrapped_count) {
	return (wrapped_count << 32) | pool_index;
}

Scheduler::Event *Scheduler::get_event(int64_t event_id) {
	if (event_id < 0) {
		return nullptr;
	}
	uint32_t pool_index{ static_cast<uint32_t>(event_id & 0xFFFFFFFF) };
	uint16_t wrapped_count{ static_cast<uint16_t>(event_id >> 32) };

	ERR_FAIL_INDEX_V(pool_index, pool.size(), nullptr);
	Event *event{ &pool[pool_index] };
	if (event->wrapped_count != wrapped_count) {
		return nullptr;
	}
	return event;
}

void Scheduler::update(int current_net_time_ms) {
	if (last_net_time_ms == -1) {
		last_net_time_ms = current_net_time_ms;
		return;
	}
	int delta_ms{ NetTime::until_signed(current_net_time_ms, last_net_time_ms) };
	if (delta_ms > 0) {
		WARN_PRINT("Scheduler update failed: resyncing network time.");
		last_net_time_ms = current_net_time_ms;
		return;
	}

	// loop over each ms bucket, then call and free entire chain
	for (int i{ 1 }; i <= abs(delta_ms); ++i) {
		int ms_i{ NetTime::offset(last_net_time_ms, i) };
		int pool_index;
		while ((pool_index = bucket_heads_i[ms_i]) != -1) {
			Event* event{ &pool[pool_index] };
			bucket_heads_i[ms_i] = event->next_i;
			Callable callable{ event->callable };
			free_event(pool_index, event);
			if (callable.is_valid()) {
				callable.call();
			}
		}
	}

	last_net_time_ms = current_net_time_ms;
}

int Scheduler::end_time_ms(int64_t event_id) {
	Event* event{ get_event(event_id) };
	if (event == nullptr) {
		return -1;
	}
	return event->net_time_ms;
}

int Scheduler::ms_until_event(int64_t event_id) {
	return NetTime::until(NetTime::now(), end_time_ms(event_id));
}

bool Scheduler::is_event_pending(int64_t event_id) {
	return get_event(event_id) != nullptr;
}

int64_t Scheduler::add_event(int net_time_ms, Callable callable) {
	ERR_FAIL_INDEX_V(net_time_ms, MAX_MS, NULL_ID);

	if (
		NetTime::has_passed(net_time_ms)
		|| (last_net_time_ms != -1 && NetTime::until_signed(net_time_ms, last_net_time_ms) >= 0)
	) {
		if (callable.is_valid()) {
			callable.call();
		}
		return NULL_ID;
	}

	if (free_head_i == -1) {
		grow_pool();
	}

	int pool_index{ free_head_i };
	Event &event{ pool[pool_index] };
	free_head_i = event.next_i;

	event.callable              = callable;
	event.net_time_ms           = net_time_ms;
	event.next_i                = bucket_heads_i[net_time_ms];
	bucket_heads_i[net_time_ms] = pool_index;

	return create_event_id(pool_index, event.wrapped_count);
}

void Scheduler::free_event(int pool_index, Event* event) {
	event->callable = Callable();
	event->wrapped_count++;
	event->next_i = free_head_i;
	free_head_i = pool_index;
}

void Scheduler::unlink_event(int pool_index) {
	int bucket_i{ pool[pool_index].net_time_ms };
	int pool_i{ bucket_heads_i[bucket_i] };

	if (pool_i == pool_index) {
		bucket_heads_i[bucket_i] = pool[pool_index].next_i;
		return;
	}
	while (pool_i != -1) {
		int next_pool_i{ pool[pool_i].next_i };
		if (next_pool_i == pool_index) {
			pool[pool_i].next_i = pool[pool_index].next_i;
			return;
		}
		pool_i = next_pool_i;
	}
	ERR_FAIL_MSG(vformat("pool_index %d not found in chain", pool_index));
}

void Scheduler::remove_event(int64_t event_id, bool fire_callable) {
	Event *event{ get_event(event_id) };
	if (event == nullptr) {
		return;
	}
	int pool_index{ static_cast<int>(event_id & 0xFFFFFFFF) };
	unlink_event(pool_index);
	Callable callable{ event->callable };
	free_event(pool_index, event);
	if (fire_callable && callable.is_valid()) {
		callable.call();
	}
}

int64_t Scheduler::update_event_time(int64_t event_id, int new_event_time_ms) {
	ERR_FAIL_INDEX_V(new_event_time_ms, MAX_MS, event_id);

	Event *event{ get_event(event_id) };
	if (event == nullptr) {
		return NULL_ID;
	}
	if (NetTime::has_passed(new_event_time_ms)) {
		remove_event(event_id, true);
		return NULL_ID;
	}
	if (event->net_time_ms == new_event_time_ms) {
		return event_id;
	}

	int pool_index{ static_cast<int>(event_id & 0xFFFFFFFF) };
	unlink_event(pool_index);

	event->net_time_ms                = new_event_time_ms;
	event->next_i                     = bucket_heads_i[new_event_time_ms];
	bucket_heads_i[new_event_time_ms] = pool_index;

	return event_id;
}
