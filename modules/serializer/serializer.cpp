#include "serializer.h"

using namespace godot;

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
	

	ClassDB::bind_method(D_METHOD(
		"pack", "types", "data_size", "byte_sizes", "properties", "node"), 
		&Serializer::pack
	);
	ClassDB::bind_method(D_METHOD(
		"pack_many", "node_queues"),
		&Serializer::pack_many
	);
	ClassDB::bind_method(D_METHOD(
		"unpack", "data", "byte_sizes", "properties", "types", "node"),
		&Serializer::unpack
	);
	ClassDB::bind_method(D_METHOD(
		"unpack_many", "packed_data"),
		&Serializer::unpack_many
	);
	
	ClassDB::bind_method(D_METHOD(
		"get_packed_data"),
		&Serializer::get_packed_data
	);

	ClassDB::bind_method(D_METHOD(
		"get_header_size"),
		&Serializer::get_header_size
	);
}

void Serializer::create_scene_config(
	int scene, Ref<PackedScene> packed_scene, Node* manager
) {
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
	configs.push_back(
		Config(package, scene, properties, types, byte_sizes, is_spawned)
	);
}

void Serializer::set_header(const Array& node_queues) {
	for (int package{0}; package < configs.size(); ++package) {
		const Array& node_queue = node_queues[package];
		if (node_queue.size() > 0) {
			const int byte_i{package / 8};
			const int bit_i{package % 8};
			m_packed_data.write[byte_i] |= (1 << bit_i);
		}
	}
}

// gets values, serializes, encodes to packed_data
void Serializer::pack_iteration(int &byte_i, int package, const Node* const node) {
	ERR_FAIL_INDEX(package, configs.size());
	const Config &config{ configs[package] };
	uint8_t* data{ m_packed_data.ptrw() };

	for (int i{0}; i < config.byte_sizes.size(); ++i) {
		int64_t byte_size{ config.byte_sizes[i] };

		ERR_FAIL_COND_MSG(
			m_byte_pos + byte_size > m_packed_data.size(),
			"OVERFLOW: "
			+ String::num_int64(m_byte_pos + byte_size) + " byte_pos + byte_size > "
			+ String::num_int64(m_packed_data.size()) + " packed_data.size()"
		);

		Variant value{node->get_indexed(properties[i])};
		ERR_FAIL_COND_MSG(value.get_type() == Variant::NIL,
			vformat(
				"property '%s' returned NIL on node '%s'", 
				properties[i], node->get_name()
			)
		);

		switch (types[i]) {
		case Variant::INT: {
			ERR_FAIL_COND_MSG(byte_size > sizeof(int32_t), "trying to put more than 4 bytes into int32_t");
			int32_t int_value{static_cast<int32_t>(value)};
			memcpy(data + m_byte_pos, &int_value, byte_size);
			break;
		}
		case Variant::STRING: {
			String str_value{value};
			int64_t max_size{MIN(str_value.length(), byte_size)};
			memcpy(data + m_byte_pos, str_value.utf8().get_data(), max_size);
			break;
		}
		case Variant::PACKED_BYTE_ARRAY: {
			PackedByteArray pba_value = value.operator PackedByteArray();
			int64_t max_size{MIN(pba_value.size(), byte_size)};
			memcpy(data + m_byte_pos, pba_value.ptr(), max_size);
			break;
		}
		default:
			ERR_FAIL_MSG(
				"Unsupported property type for index " + String::num_int64(i) + 
				" in " + Variant(properties).stringify() + ": " +
				value.get_type_name(value.get_type()) +
				" while packing node " + String(node->get_name())
			);
		}
		m_byte_pos += byte_size;
	}
}




void Serializer::pack_many(const Array& node_queues) {
	ERR_FAIL_COND_MSG(m_configs.size() <= 0, "m_configs is empty. did save_configs work?");
	ERR_FAIL_COND_MSG(node_queues.size() != m_configs.size(), vformat("node_queues.size() %d != m_configs.size() %d", node_queues.size(), m_configs.size()));

	uint32_t packages_total_b{0};
	for (int package{0}; package < m_configs.size(); ++package) {
		const Array& node_queue = node_queues[package];
		if (node_queue.size() > 1 && !is_stacked(package)) {
			return;
		}
		packages_total_b += m_configs[package].m_public_size_b * node_queue.size();
	}

	uint32_t packed_data_size{m_header_size + packages_total_b};
	m_packed_data.resize(packed_data_size);
	memset(m_packed_data.ptrw(), 0, packed_data_size);
	set_header(node_queues);
	m_byte_pos = m_header_size;

	for (int package{0}; package < m_configs.size(); ++package) {
		Array node_queue{node_queues[package]};
		for (size_t node_i{0}; node_i < node_queue.size(); ++node_i) {
			const Config& config{m_configs[package]};
			Object* obj = node_queue[node_i];
			ERR_FAIL_NULL_MSG(obj, "obj is null");
			ERR_FAIL_COND_MSG(!obj->is_class("Node"), vformat("obj is not a Node: %s", obj->get_class()));
			Node* node = Object::cast_to<Node>(obj);
			ERR_FAIL_NULL_MSG(node, "cast to Node failed");

			pack_iteration(
				config.m_types, config.m_value_sizes_b, config.m_properties, node
			);
		}
	}
}

// deserializes, decodes and sets variables in a node
void Serializer::unpack_iteration(
	const PackedByteArray& data,
	const PackedInt32Array& byte_sizes,
	const PackedStringArray& properties,
	const PackedInt32Array& types,
	Node* const node
) {
	const uint8_t* data_ptr{data.ptr()};

	for (int i = 0; i < byte_sizes.size(); ++i) {
		int32_t byte_size{byte_sizes[i]};
		String property{properties[i]};

		switch (types[i]) {
		case Variant::INT: {
			uint32_t int_value = 0;
			for (int j = 0; j < byte_size; ++j)
				int_value |= static_cast<uint32_t>(data_ptr[m_byte_pos + j]) << (8 * j);
			node->set_indexed(property, int_value);
			break;
		}
		case Variant::STRING: {
			node->set_indexed(
				property, String::utf8((const char*)(data_ptr + m_byte_pos), byte_size)
			);
			break;
		}
		case Variant::PACKED_BYTE_ARRAY: {
			PackedByteArray pba_value;
			pba_value.resize(byte_size);
			memcpy(pba_value.ptrw(), data_ptr + m_byte_pos, byte_size);
			node->set_indexed(property, pba_value);
			break;
		}
		default:
			ERR_FAIL_MSG(
				"Unsupported property type for " + properties[i] + 
				": " + String::num(types[i])
			);
		}

		m_byte_pos += byte_size;
	}
}

bool Serializer::in_occupancy_mask(PackedByteArray& packed_data, int64_t package) {
	return (packed_data[package / 8] >> (package % 8)) & 1;
}

PackedByteArray Serializer::unpack_many(PackedByteArray packed_data, int64_t remote_id) {
	size_t stack_sizes_i{0};
	m_byte_pos = m_header_size;

	ERR_FAIL_COND_V_MSG(
		get_header_size() >= packed_data.size(), PackedByteArray(),
		vformat("packed_data is smaller than a header (%d)", packed_data.size())
	);

	for (int64_t package = 0; package < m_configs.size(); ++package) {
		

		if (is_stacked(package)) { ++stack_sizes_i; }
		if (!in_occupancy_mask(packed_data, package)) { continue; } 

		size_t stack_size{1};
		if (is_stacked(package)) { //stacked packages will only reach here if in occupancy mask
			stack_size = packed_data[m_occupancy_size + stack_sizes_i - 1];
			ERR_FAIL_COND_V_MSG(
				stack_size == 0,
				PackedByteArray(),
				vformat("occupancy mask is set, but 0 stack size for package %d", package)
			);
		}
		Config config{m_configs[package]};

		if (m_configs[package].m_only_client_targets) {
			m_byte_pos += config.m_public_size_b * stack_size;
			continue;
		}

		for (size_t node_i{0}; node_i < stack_size; ++node_i) {

			String scoped_name{};
			uint64_t byte_pos{m_byte_pos};

			for (int i{0}; i < config.m_scene_config.m_scope + 1; ++i) {
				int size_b{config.m_value_sizes_b[i]};
				if (i > 0) { scoped_name += "_"; }

				switch (size_b) {
				case 1:
					scoped_name += itos(packed_data.decode_u8(byte_pos));
					break;
				case 2:
					scoped_name += itos(packed_data.decode_u16(byte_pos));
					break;
				case 3:
					scoped_name += itos(packed_data[byte_pos] | (packed_data[byte_pos + 1] << 8) | (packed_data[byte_pos + 2] << 16));
					break;
				case 4:
					scoped_name += itos(packed_data.decode_u32(byte_pos));
					break;
				}
				
				byte_pos += size_b;
			}

			const Node* manager{config.m_scene_config.m_manager};
			ERR_FAIL_NULL_V_MSG(
				manager, PackedByteArray(), "scene config manager is null"
			);
			Node* node{manager->get_node_or_null(scoped_name)};

			if (node == nullptr) {
				return PackedByteArray();
			}

			ERR_FAIL_COND_V_MSG(
				m_byte_pos + config.m_public_size_b > packed_data.size(), PackedByteArray(),
				vformat("cannot run unpack_iteration as not enough bytes remain in packed_data: byte_pos %d + package_size %d > data size %d",
					m_byte_pos, config.m_public_size_b, packed_data.size())
			);
			unpack_iteration(
				packed_data,
				config.m_value_sizes_b,
				config.m_properties,
				config.m_types,
				node
			);
			m_replication->emit_signal("package_replicated", package, node, remote_id);
		}
	}
	ERR_FAIL_COND_V_MSG(
		m_byte_pos != packed_data.size(), PackedByteArray(),
		vformat("unpack_many did not consume all bytes: pos %d, size %d", m_byte_pos, packed_data.size())
	);
	clear_server_target_occupancies(packed_data);
	slice_public_data(packed_data);
	return packed_data;
}
