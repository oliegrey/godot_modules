#include "serializer.h"

void Serializer::_bind_methods() {
	ClassDB::bind_static_method(
        "Serializer",
        D_METHOD("create_scene_config", "scene", "packed_scene", "manager"),
        &Serializer::create_scene_config
    );
	ClassDB::bind_static_method(
        "Serializer",
        D_METHOD(
			"create_config",
			"package",
			"scene",
			"properties",
			"types",
			"value_sizes_b",
			"is_spawned"
		),
        &Serializer::create_config
    );
	ClassDB::bind_static_method("Serializer", D_METHOD("is_spawned", "package"), &Serializer::is_spawned);
	ClassDB::bind_static_method("Serializer", D_METHOD("spawn_package", "package", "data"), &Serializer::spawn_package);

	ClassDB::bind_static_method("Serializer", D_METHOD("pack", "node_queues"), &Serializer::pack);
	ClassDB::bind_static_method("Serializer", D_METHOD("unpack", "packed_data", "sender_id"), &Serializer::unpack, DEFVAL(0));
}

void Serializer::create_scene_config(
	int scene, Ref<PackedScene> packed_scene, Node* manager
) {
	ERR_FAIL_COND_MSG(scene != static_cast<int>(scene_configs.size()), vformat("scene %d in incorrect order", scene));
	ERR_FAIL_NULL(packed_scene);
	ERR_FAIL_NULL(manager);
	scene_configs.push_back(SceneConfig(scene, packed_scene, manager));
}

void Serializer::create_config(
	int package,
	int scene,
	PackedStringArray properties,
	PackedInt32Array types,
	PackedInt32Array byte_sizes,
	bool is_spawned
) {
	ERR_FAIL_COND_MSG(package != static_cast<int>(configs.size()), vformat("package %d in incorrect order", package)); 
    ERR_FAIL_INDEX(scene, scene_configs.size());
    ERR_FAIL_COND(types.size() != properties.size());
    ERR_FAIL_COND(byte_sizes.size() != properties.size());
	ERR_FAIL_COND(!Config::types_valid(types));
	ERR_FAIL_COND(!debug_ensure_properties_exist());
	configs.push_back(Config(package, scene, properties, types, byte_sizes, is_spawned));
	header_size = (static_cast<int>(configs.size()) + 7) / 8;
}

bool Serializer::is_spawned(int package) {
	return configs[package].is_spawned;
}

void Serializer::set_header(PackedByteArray &packed_data, const Array& node_queues) {
	for (int package{0}; package < configs.size(); ++package) {
		const Array& node_queue = node_queues[package];
		if (node_queue.size() > 0) {
			const int byte_i{package / 8};
			const int bit_i{package % 8};
			packed_data.write[byte_i] |= (1 << bit_i);
		}
	}
}

int Serializer::get_packed_data_size(const Array& node_queues) {
	int packed_data_size{ header_size };
	for (int package{0}; package < configs.size(); ++package) {
		const Array& node_queue{ node_queues[package] };
		if (node_queue.size() <= 0) { continue; }
		constexpr int COUNT_BYTES{ 1 };
		packed_data_size += COUNT_BYTES + configs[package].total_bytes * node_queue.size();
	}
	return packed_data_size;
}

Node* Serializer::spawn_package(int package, Dictionary data) {
#ifdef DEBUG_ENABLED
	ERR_FAIL_INDEX_V(package, configs.size(), nullptr);
#endif

	const Config &config{ configs[package] };

#ifdef DEBUG_ENABLED
	for (const String &string_path : config.property_path_strings) {
		ERR_FAIL_COND_V_MSG(
			!data.has(string_path), nullptr,
			vformat("missing path %s (package %d)", string_path, package)
		);
	}
	ERR_FAIL_NULL_V(config.scene_config, nullptr);
	ERR_FAIL_NULL_V(config.scene_config->packed_scene, nullptr);
#endif

	Node *node{ config.scene_config->packed_scene->instantiate() };
#ifdef DEBUG_ENABLED
	ERR_FAIL_NULL_V_MSG(node, nullptr, vformat("failed to instantiate package node %s", package));
#endif
	for (int i{ 0 }; i < config.property_count; ++i) {
		const Vector<StringName> &path{ config.property_paths[i] };
		const String &string_path{ config.property_path_strings[i] };

		Variant data_value{ data.get(string_path, Variant()) };
		if (i == 0) {
			node->set_name(String::num_int64(data_value));
		} else if (data_value.get_type() == Variant::NIL) {
			continue;
		}

		bool is_set{ false };
		node->set_indexed(path, data_value, &is_set);
		if (!is_set) {
			memdelete(node);
			ERR_FAIL_V_MSG(nullptr, vformat("setting %s failed (package %d)", string_path, package));
		}
	}

	config.scene_config->manager->add_child(node);
	return node;
}

bool Serializer::pack_node(
	PackedByteArray &packed_data, int &byte_i, const Object* const object, const Config &config
) {
	ERR_FAIL_COND_V(byte_i + config.total_bytes > packed_data.size(), false);
	uint8_t* data_ptr{ packed_data.ptrw() };

	for (int i{0}; i < config.property_count; ++i) {
		int64_t byte_size{ config.byte_sizes[i] };

		Variant value{ object->get_indexed(config.property_paths[i]) };
		ERR_FAIL_COND_V_MSG(
			value.get_type() == Variant::NIL, false,
			vformat(
				"property '%s' returned NIL on object of class '%s'",
				config.property_paths[i], object->get_class_name()
			)
		);

		switch (config.types[i]) {
		case Variant::INT: {
			uint64_t int_value{ static_cast<uint64_t>(value) };
			memcpy(data_ptr + byte_i, &int_value, byte_size);
			break;
		}
		case Variant::STRING: {
			String str_value{ value };
			int64_t max_size{ MIN(str_value.length(), byte_size) };
			memcpy(data_ptr + byte_i, str_value.utf8().get_data(), max_size);
			break;
		}
		case Variant::PACKED_BYTE_ARRAY: {
			PackedByteArray pba_value = value.operator PackedByteArray();
			int64_t max_size{MIN(pba_value.size(), byte_size)};
			memcpy(data_ptr + byte_i, pba_value.ptr(), max_size);
			break;
		}
		default:
			ERR_FAIL_V_MSG(
				false, "Unsupported property type for index " + String::num_int64(i) + 
				" in " + Variant(config.property_paths[i]).stringify() + ": " +
				value.get_type_name(value.get_type()) +
				" while packing object of class " + object->get_class_name()
			);
		}
		byte_i += byte_size;
	}
	return true;
}

PackedByteArray Serializer::pack(const Array& node_queues) {
	ERR_FAIL_COND_V_MSG(configs.size() <= 0, PackedByteArray(), "m_configs is empty. did save_configs work?");
	ERR_FAIL_COND_V_MSG(
		node_queues.size() != configs.size(), PackedByteArray(),
		vformat("node_queues.size() %d != m_configs.size() %d", node_queues.size(), static_cast<int>(configs.size()))
	);

	PackedByteArray packed_data{};
	packed_data.resize(get_packed_data_size(node_queues));
	packed_data.fill(0);
	set_header(packed_data, node_queues);
	int byte_i{ header_size };

	for (int package{0}; package < configs.size(); ++package) {
		const Array node_queue{ node_queues[package] };
		const int queue_size{ node_queue.size() };
		ERR_FAIL_COND_V_MSG(node_queue.size() > 255, PackedByteArray(), "node queue is too large for count");
		if (queue_size <= 0) { continue; }

		const Config& config{ configs[package] };
		packed_data.write[byte_i] = static_cast<uint8_t>(node_queue.size());
		++byte_i;

		for (int node_i{0}; node_i < node_queue.size(); ++node_i) {
			Object* object{ node_queue[node_i] };
			ERR_FAIL_NULL_V_MSG(object, PackedByteArray(), vformat("object null for package %d", package));
			bool is_packed{ pack_node(packed_data, byte_i, object, config) };
			if (!is_packed) { return PackedByteArray(); }
		}
	}
	return packed_data;
}

bool Serializer::unpack_node(
	const PackedByteArray& packed_data, int &byte_i, Node *node, const Config & config
) {
	const uint8_t* data_ptr{ packed_data.ptr() };

	for (int i{ 1 }; i < config.property_count; ++i) {
		int64_t byte_size{ config.byte_sizes[i] };
		const Vector<StringName> &property{ config.property_paths[i] };
		const int type{ config.types[i] };

		switch (type) {
		case Variant::INT: {
			uint64_t int_value{ 0 };
			for (int j{ 0 }; j < byte_size; ++j)
				int_value |= static_cast<uint64_t>(data_ptr[byte_i + j]) << (8 * j);
			node->set_indexed(property, int_value);
			break;
		}
		case Variant::STRING: {
			const char *first_char{ reinterpret_cast<const char*>(data_ptr + byte_i) };
			node->set_indexed(property, String::utf8(first_char, byte_size));
			break;
		}
		case Variant::PACKED_BYTE_ARRAY: {
			PackedByteArray pba_value;
			pba_value.resize(byte_size);
			memcpy(pba_value.ptrw(), data_ptr + byte_i, byte_size);
			node->set_indexed(property, pba_value);
			break;
		}
		default:
			ERR_FAIL_V_MSG(false, vformat("type %d invalid (property %s)", type, property));
		}

		byte_i += byte_size;
	}
	return true;
}

bool Serializer::unpack(const PackedByteArray &packed_data, int sender_id) {
	ERR_FAIL_COND_V_MSG(packed_data.size() < 3, false, vformat("packed_data is too small %d", packed_data.size()));

	int byte_i{ header_size };

	for (int64_t package = 0; package < static_cast<int64_t>(configs.size()); ++package) {
		const bool has_package{ ((packed_data[package / 8] >> (package % 8)) & 1) != 0 };
		if (!has_package) {
			continue;
		} 

		const Config &config{ configs[package] };
		ERR_FAIL_COND_V(sender_id != 0 && config.is_spawned, false);
		ERR_FAIL_COND_V(byte_i >= packed_data.size(), false);
		const int stack_size{ packed_data[byte_i] };
		++byte_i;

		ERR_FAIL_COND_V_MSG(byte_i + stack_size * config.total_bytes > packed_data.size(), false, "not enough data provided");

		for (int node_i{0}; node_i < stack_size; ++node_i) {
			const int id_byte_size{ config.byte_sizes[0] };
			uint32_t node_id{ 0 };
			for (int i{ 0 }; i < id_byte_size; ++i) {
				node_id |= static_cast<uint32_t>(packed_data[byte_i + i]) << (8 * i);
			}
			byte_i += id_byte_size;

			const Node* manager{ config.scene_config->manager };
			String node_name{ String::num_int64(node_id) };
			Node* node{ manager->get_node_or_null(node_name) };

			if (sender_id != 0) {
				const bool owns{ node->has_method("is_owned_by") && static_cast<bool>(node->call("is_owned_by", sender_id)) };
				if (!owns) {
					WARN_PRINT(vformat("peer %d tried to write node %s (package %d)", sender_id, node_name, package));
					byte_i += config.total_bytes - id_byte_size;
					continue;
				}
			}

			if (node == nullptr) {
				if (!config.is_spawned) {
					WARN_PRINT("failed to find node to replicate data to");
					byte_i += config.total_bytes - id_byte_size; 
					continue;
				}
				node = config.scene_config->packed_scene->instantiate();
				node->set_name(node_name);
				bool is_set{ false };
				node->set_indexed(config.property_paths[0], static_cast<int64_t>(node_id), &is_set);
				if (!is_set) {
					memdelete(node);
					ERR_FAIL_V_MSG(false, vformat("unpack: setting id property %s failed", config.property_paths[0]));
				}
			}

			const bool node_unpacked{ unpack_node(packed_data, byte_i, node, config) };
			if (!node_unpacked) {
				return false;
			} else if (config.is_spawned && !node->is_inside_tree()) {
				config.scene_config->manager->add_child(node);
			}
		}
	}
	ERR_FAIL_COND_V_MSG(byte_i != packed_data.size(), false, vformat("%d unconsumed bytes", packed_data.size() - byte_i));
	return true;
}

void Serializer::get_class_props(const StringName &cls, List<PropertyInfo> &r_props) {
	r_props.clear();
	if (cls == StringName()) {
		return;
	}
	if (ClassDB::class_exists(cls)) {
		ClassDB::get_property_list(cls, &r_props);
		return;
	}
	if (ScriptServer::is_global_class(cls)) {
		Ref<Script> script = ResourceLoader::load(ScriptServer::get_global_class_path(cls));
		if (script.is_valid()) {
			script->get_script_property_list(&r_props);
		}
	}
}

bool Serializer::find_prop(const List<PropertyInfo> &props, const StringName &name, PropertyInfo &r_prop) {
	for (const PropertyInfo &p : props) {
		if (p.name == name) {
			r_prop = p;
			return true;
		}
	}
	return false;
}

bool Serializer::debug_ensure_properties_exist() {
	bool all_base_found{ true };

	for (const Config &config : configs) {
		ERR_FAIL_NULL_V(config.scene_config, false);
		Node *node{ config.scene_config->packed_scene->instantiate() };
		ERR_CONTINUE_MSG(node == nullptr, vformat("failed to instantiate scene %d", config.scene));

		for (int i{0}; i < config.property_count; ++i) {
			const Vector<StringName> &segs{ config.property_paths[i] };

			// full path string, for messages
			String full_path;
			for (int s{0}; s < segs.size(); ++s) {
				if (s > 0) { full_path += ":"; }
				full_path += String(segs[s]);
			}

			List<PropertyInfo> props;
			node->get_property_list(&props);
			String path;

			for (int s{0}; s < segs.size(); ++s) {
				if (s > 0) { path += ":"; }
				path += String(segs[s]);

				// type unresolvable further - trust engine
				if (props.is_empty()) { break; }

				PropertyInfo prop;
				if (!find_prop(props, segs[s], prop)) {
					const String msg{ vformat(
						"%s property %s from %s not found for package %d (scene %d)",
						s == 0 ? "base" : "sub", path, full_path, config.package, config.scene
					) };
					if (s == 0) {
						ERR_PRINT(msg);
						all_base_found = false;
					} else {
						WARN_PRINT(msg);
					}
					break;
				}

				// resolve the next level's properties
				StringName next_class{ prop.class_name };
				if (next_class == StringName() && prop.hint == PROPERTY_HINT_RESOURCE_TYPE) {
					next_class = StringName(prop.hint_string);
				}
				get_class_props(next_class, props);
			}
		}
		memdelete(node);
	}
	return all_base_found;
}
