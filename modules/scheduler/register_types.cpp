#include "register_types.h"

#include "core/object/class_db.h"
#include "scheduler.h"

void initialize_scheduler_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	ClassDB::register_abstract_class<Scheduler>();
}

void uninitialize_scheduler_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
