#include "register_types.h"

#include "core/object/class_db.h"
#include "net_time.h"

void initialize_net_time_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	ClassDB::register_abstract_class<NetTime>();
}

void uninitialize_net_time_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
