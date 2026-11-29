#ifndef SERIALIZER_H
#define SERIALIZER_H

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
		const PackedStringArray properties;
		const PackedInt32Array types;
		const PackedInt32Array byte_sizes;
		const bool is_spawned;
		const int total_b;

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
			properties{ p_properties },
			types{ p_types },
			byte_sizes{ p_byte_sizes },
			is_spawned{ p_is_spawned },
			total_b{ sum_sizes(p_byte_sizes) } {
			ERR_FAIL_INDEX(scene, scene_configs.size());
			scene_config = &scene_configs[scene];
			ERR_FAIL_COND(types.size() != properties.size());
			ERR_FAIL_COND(byte_sizes.size() != properties.size());
			ERR_FAIL_COND(!types_valid(types));
			m_header_size = static_cast<int>(std::ceil(configs.size() / 8.0));
		}

	private:
		static int sum_sizes(const PackedInt32Array &sizes) {
			int total{0};
			for (int64_t i{0}; i < sizes.size(); ++i) { total += sizes[i]; }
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
	void set_header(const Array& node_queues);
	void pack_iteration(int &byte_i, int package, const Node* const node);


	bool in_occupancy_mask(PackedByteArray& packed_data, int64_t package);

	void clear_server_target_occupancies(PackedByteArray& packed_data);

	void slice_public_data(PackedByteArray& packed_data);

	void unpack_iteration(
		const PackedByteArray& data,
		const PackedInt32Array& byte_sizes,
		const PackedStringArray& properties,
		const PackedInt32Array& types,
		Node* const node
	);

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



	PackedByteArray get_packed_data() { return m_packed_data; }

	void pack(
		const PackedInt32Array& types,
		const int64_t data_size,
		const PackedInt32Array& byte_sizes,
		const PackedStringArray& properties,
		const Node* const node
	) { 
		m_byte_pos = 0;
		m_packed_data.resize(data_size);
		memset(m_packed_data.ptrw(), 0, data_size);
		pack_iteration(types, byte_sizes, properties, node); 
	}

	void pack_many(const Array& node_queues);

	void unpack(
		const PackedByteArray& data,
		const PackedInt32Array& byte_sizes,
		const PackedStringArray& properties,
		const PackedInt32Array& types,
		Node* const node
	) { 
		m_byte_pos = 0;
		unpack_iteration(data, byte_sizes, properties, types, node); 
	}

	PackedByteArray unpack_many(
		const PackedByteArray packed_data, int64_t remote_id
	);

	int get_header_size() { return m_header_size; }
};

#endif
