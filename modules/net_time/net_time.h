#pragma once

#include "core/object/object.h"
#include "core/os/time.h"

// demoting instead of using wrap logic throws out the top bits, works for both polarities
// precision is half of MAX_MS or MAX_MS - passed window
class NetTime : public Object {
	GDCLASS(NetTime, Object);

public:
	static constexpr int MAX_TIME_BYTES{ 2 }; // hardcoded as uint16_t throughout
	static constexpr int MAX_TIME_BITS{ MAX_TIME_BYTES * 8 };
	static constexpr int MAX_MS{ 1 << MAX_TIME_BITS };
	static constexpr double MAX_S{ MAX_MS / 1000.0 };
	static constexpr uint16_t DEFAULT_WINDOW{ static_cast<uint16_t>(MAX_MS / 2) };
	inline static int server_delta_ms{ 0 }; // distance from client to server time

protected:
	static void _bind_methods();

public:
	static void set_server_delta_ms(int _server_delta_ms);
	static uint16_t now();
	static uint16_t offset(uint16_t net_time_ms, int delta_ms);
	static uint16_t until(uint16_t from, uint16_t to);
	static uint16_t since(uint16_t from, uint16_t to);
	static int16_t until_signed(uint16_t from, uint16_t to);
	static int16_t since_signed(uint16_t from, uint16_t to);
	static bool has_passed(uint16_t net_time_ms, uint16_t window_ms = DEFAULT_WINDOW);
};
