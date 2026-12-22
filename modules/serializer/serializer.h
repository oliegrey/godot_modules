#pragma once

#include <vector>

#include "core/variant/variant.h"
#include "scene/resources/packed_scene.h"
#include "core/object/class_db.h"
#include "core/object/script_language.h"
#include "core/io/resource_loader.h"

class Serializer: public Object {
	GDCLASS(Serializer, Object)

private:
	struct SceneConfig {
		int scene;
		const Ref<PackedScene> packed_scene;
		Node* const manager;

		SceneConfig(int p_scene, Ref<PackedScene> p_packed_scene, Node* p_manager) :
			scene{ p_scene }, packed_scene{ p_packed_scene }, manager{ p_manager } {
		}
	};

	struct Config {
		const int package;
		const int scene;
		SceneConfig *scene_config;
		const int property_count;
		const PackedStringArray property_path_strings;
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
			property_count{ static_cast<int>(p_properties.size()) },
			property_path_strings{ p_properties },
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
	inline static int header_size{ 0 };

private:
	static void set_header(PackedByteArray &packed_data, const Array& node_queues);
	static int get_packed_data_size(const Array& node_queues);
	static Node* spawn_package(int package, Dictionary data);
	static bool pack_node(PackedByteArray &packed_data, int &byte_i, const Object* const object, const Config &config);
	static bool unpack_node(const PackedByteArray& data, int &byte_i, Node *node, const Config &config);
	static void get_class_props(const StringName &cls, List<PropertyInfo> &r_props);
	static bool find_prop(const List<PropertyInfo> &props, const StringName &name, PropertyInfo &r_prop);
	static bool debug_ensure_properties_exist();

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
	static bool is_spawned(int package);

	static PackedByteArray pack(const Array& node_queues);
	static bool unpack(const PackedByteArray &packed_data, int sender_id = 0);
};
