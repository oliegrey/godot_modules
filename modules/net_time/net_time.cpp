#include "net_time.h"
#include "core/object/class_db.h"
#include "modules/scheduler/scheduler.h"

void NetTime::_bind_methods() {
	ClassDB::bind_static_method(
		"NetTime", D_METHOD("set_server_delta_ms", "server_delta_ms"),
		&NetTime::set_server_delta_ms
	);
	ClassDB::bind_static_method(
		"NetTime", D_METHOD("now"),
		&NetTime::now
	);
	ClassDB::bind_static_method(
		"NetTime", D_METHOD("offset", "net_time_ms", "delta_ms"),
		&NetTime::offset
	);
	ClassDB::bind_static_method(
		"NetTime", D_METHOD("until", "from", "to"),
		&NetTime::until
	);
	ClassDB::bind_static_method(
		"NetTime", D_METHOD("since", "from", "to"),
		&NetTime::since
	);
	ClassDB::bind_static_method(
		"NetTime", D_METHOD("has_passed", "net_time_ms", "window_ms"),
		&NetTime::has_passed, DEFVAL(DEFAULT_WINDOW)
	);
}

void NetTime::set_server_delta_ms(int _server_delta_ms) {
	server_delta_ms = _server_delta_ms;
}

uint16_t NetTime::now() {
	return static_cast<uint16_t>(Time::get_singleton()->get_ticks_msec() + server_delta_ms);
}

uint16_t NetTime::offset(uint16_t net_time_ms, int delta_ms) {
	return static_cast<uint16_t>(net_time_ms + delta_ms);
}

uint16_t NetTime::until(uint16_t from, uint16_t to) {
	return static_cast<uint16_t>(to - from);
}

uint16_t NetTime::since(uint16_t from, uint16_t to) {
	return static_cast<uint16_t>(from - to);
}

int16_t NetTime::until_signed(uint16_t from, uint16_t to) {
	return static_cast<int16_t>(static_cast<uint16_t>(to - from));
}

int16_t NetTime::since_signed(uint16_t from, uint16_t to) {
	return static_cast<int16_t>(static_cast<uint16_t>(from - to));
}

bool NetTime::has_passed(uint16_t net_time_ms, uint16_t window_ms) {
	return until(now(), net_time_ms) > window_ms;
}
