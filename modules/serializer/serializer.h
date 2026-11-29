#pragma once

#include <cmath>
#include <vector>

#include "core/variant/variant.h"
#include "core/variant/typed_array.h"
#include "scene/main/node.h"
#include "scene/resources/packed_scene.h"

class Serializer: public Node {
	GDCLASS(Serializer, Node)

private:
	struct SceneConfig {
		int scene;
		const Ref<PackedScene> packed_scene;
		const Node* const manager;

		SceneConfig(int p_scene, Ref<PackedScene> p_packed_scene, Node* p_manager) :
			scene{ p_scene }, packed_scene{ p_packed_scene }, manager{ p_manager } {
		}
	};

	// for spawn configs, server -> client. for client input configs, client -> server,
	// server processes then manually (if valid), server -> clients.
	struct Config {
		const int package;
		const int scene;
		SceneConfig *scene_config;
		const int property_count;
		Vector<Vector<StringName>> property_paths;
		const PackedInt32Array types;
		const PackedInt32Array byte_sizes;
		const bool is_spawned;
		const int total_bytes;

		Config(
			int p_package,
			int p_scene,
			const PackedStringArray &p_properties,
			const PackedInt32Array &p_types,
			const PackedInt32Array &p_byte_sizes,
			bool p_is_spawned
		) :
			package{ p_package },
			scene{ p_scene },
			property_count{ p_properties.size() },
			types{ p_types },
			byte_sizes{ p_byte_sizes },
			is_spawned{ p_is_spawned },
			total_bytes{ sum_sizes(p_byte_sizes) } {
			scene_config = &scene_configs[scene];
			property_paths.resize(p_properties.size());
			for (int i{0}; i < p_properties.size(); ++i) {
				property_paths.write[i] = NodePath(p_properties[i]).get_as_property_path().get_subnames();
			}
		}

		static int sum_sizes(const PackedInt32Array &sizes) {
			int total{0};
			for (int64_t i{0}; i < sizes.size(); ++i) {
				total += sizes[i];
			}
			return total;
		}

		static bool types_valid(const PackedInt32Array &types) {
			for (int64_t i{0}; i < types.size(); ++i) {
				const int t{types[i]};
				if (t != Variant::INT && t != Variant::PACKED_BYTE_ARRAY && t != Variant::STRING) {
					return false;
				}
			}
			return true;
		}
	};

private:
	inline static std::vector<Config> configs{};
	inline static std::vector<SceneConfig> scene_configs{};
	inline static int m_header_size;

	Node* m_replication;

private:
	void set_header(PackedByteArray &packed_data, const Array& node_queues);
	int get_packed_data_size(const Array& node_queues);
	bool pack_iteration(
		PackedByteArray &packed_data, int &byte_i, int package, const Object* const object
	);
	void unpack_iteration(const PackedByteArray& data, int byte_i, Node *node, const Config &config);

protected:
	static void _bind_methods();

public:
	static void create_scene_config(int scene, Ref<PackedScene> packed_scene, Node* manager);
	static void create_config(
		int package,
		int scene,
		PackedStringArray _properties,
		PackedInt32Array _types,
		PackedInt32Array _value_sizes_b,
		bool _is_spawned
	);

	PackedByteArray pack(const Array& node_queues);
	bool unpack(const PackedByteArray &packed_data);
};
