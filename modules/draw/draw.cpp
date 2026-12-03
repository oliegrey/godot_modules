#include "draw.h"

#include "modules/tile/tile.h"
#include "modules/bit_grid_2d/bit_grid_2d.h"
#include "scene/main/scene_tree.h"
#include "scene/main/window.h"

void Draw::_bind_methods() {
	ClassDB::bind_static_method(
		"Draw", D_METHOD(
			"initialize",
			"p_stream_column_layers",
			"segment_grid_size",
			"stream_grid_size"
		),
		&Draw::initialize
	);
	ClassDB::bind_static_method(
		"Draw", D_METHOD("get_stream_column_layers"), &Draw::get_stream_column_layers
	);
	ClassDB::bind_static_method(
		"Draw", D_METHOD("get_column_layers_at_gpos", "stream_gpos_x"),
		&Draw::_get_column_layers_at_gpos
	);
	ClassDB::bind_static_method(
		"Draw", D_METHOD(
			"segment", "stream_gpos_x", "w_seg", "drawn_indexes", "tile_data", "dug_bitgrid"
		),
		&Draw::segment
	);
	ClassDB::bind_static_method("Draw", D_METHOD("dig_gpos", "w_gpos"), &Draw::dig_gpos);
	ClassDB::bind_static_method("Draw", D_METHOD("dig_rect", "w_rect"), &Draw::dig_rect);
}

void Draw::initialize(
	TypedArray<Array> p_stream_column_layers,
	const Vector2i segment_grid_size,
	const Vector2i stream_grid_size
) {
	Ref<Draw> draw;
	draw.instantiate();

	ERR_FAIL_COND_MSG(segment_grid_size.x <= 0 && segment_grid_size.y <= 0, "segment_grid_size area == 0");
	draw->m_segment_cell_count = segment_grid_size.x * segment_grid_size.y;
	draw->m_segment_grid_size = segment_grid_size;

	SceneTree *tree = SceneTree::get_singleton();
	ERR_FAIL_NULL(tree);
	Node *gi = tree->get_root()->get_node_or_null(NodePath("/root/GI"));
	ERR_FAIL_NULL(gi);

	stream_column_layers.resize(p_stream_column_layers.size());
	for (int column_i{ 0 }; column_i < p_stream_column_layers.size(); ++column_i) {
		Array stream_column{ p_stream_column_layers[column_i] };
		stream_column_layers[column_i].resize(stream_column.size());

		for (int tml_i{ 0 }; tml_i < stream_column_layers[column_i].size(); ++tml_i) {
			TileMapLayer *tm_layer{ Object::cast_to<TileMapLayer>(stream_column[tml_i]) };
			ERR_CONTINUE(tm_layer == nullptr);
			gi->add_child(tm_layer);
			stream_column_layers[column_i][tml_i] = tm_layer;
		}
	}
}

TypedArray<Array> Draw::get_stream_column_layers() {
	TypedArray<Array> _stream_column_layers;
	_stream_column_layers.resize(stream_column_layers.size());

	for (size_t i = 0; i < stream_column_layers.size(); i++) {
		_stream_column_layers[i] = get_column_layers(stream_column_layers[i]);
	}
	return _stream_column_layers;
}

TypedArray<TileMapLayer> Draw::get_column_layers(
	const LocalVector<TileMapLayer *> &column_layers
) {
	TypedArray<TileMapLayer> layers;
	layers.resize(column_layers.size());
	for (size_t j = 0; j < column_layers.size(); j++) {
		layers[j] = column_layers[j];
	}
	return layers;
}

TypedArray<TileMapLayer> Draw::_get_column_layers_at_gpos(const int64_t stream_gpos_x) {
	LocalVector<TileMapLayer*> column_layers{ get_column_layers_at_gpos(stream_gpos_x) };
	return column_layers.size() > 0 ? get_column_layers(column_layers) : TypedArray<TileMapLayer>();
}

LocalVector<TileMapLayer*> Draw::get_column_layers_at_gpos(const int64_t stream_gpos_x) {
	for (LocalVector<TileMapLayer*> column_layers : stream_column_layers) {
		int64_t tml_global_position{ column_layers[0]->get_global_position().x };
		int64_t tml_stream_gpos_x{ tml_global_position / m_segment_grid_size.x };
		if (tml_stream_gpos_x == stream_gpos_x) {
			return column_layers;
		}
	}
	return LocalVector<TileMapLayer*>();
}



void Draw::segment(
	const int64_t stream_gpos_x,
	const int64_t w_seg,
	const PackedInt64Array &drawn_indexes,
	const PackedByteArray &tile_data,
	Ref<BitGrid2D> dug_bitgrid
) {
	const LocalVector<TileMapLayer*> column_layers{ get_column_layers_at_gpos(stream_gpos_x) };
	TileMapLayer *background_layer{ Object::cast_to<TileMapLayer>(column_layers[Tile::BACKGROUND]) };

	for (int64_t bits : drawn_indexes) {
		if (bits == -1) { // end reached
			break;
		}

		const int64_t seg_cell_i{ bits & 0xFFFF };
		const int64_t tile_i{ tile_data[seg_cell_i] };
		const int64_t layers_i{ seg_cell_i / m_segment_cell_count };

		if (
			dug_bitgrid->is_cell_i_set(seg_cell_i % m_segment_cell_count)
			&& tile_data[Tile::INTERACTABLE] == 255 // not an interactable
		) {
			const Vector2i dug_atlas_coords{ Tile::get_tile(Tile::DUG)->get_atlas_coords() }; 
			const Vector2i gpos{
				static_cast<int32_t>((bits >> 16) & 0xFFFF),
				static_cast<int32_t>((bits >> 32) & 0xFFFF)
			};
			background_layer->set_cell(gpos, 0, dug_atlas_coords);

			// if layer_name that spawns mirror then spawn

			// if tile being dug is linked to another tile gpos being dug, dig that tile too
			// maybe link so we can set tiles directly too i.e. dig this material and 3 lava spawn
			// or 3 robots
		}

		ERR_FAIL_INDEX(layers_i, column_layers.size());
		TileMapLayer *layer{ Object::cast_to<TileMapLayer>(column_layers[seg_cell_i / m_segment_cell_count]) };

		Ref<Tile> tile{ Tile::get_tile(tile_i) };
		if (tile == Ref<Tile>()) {
			continue;
		}

		const Vector2i gpos{
			static_cast<int32_t>((bits >> 16) & 0xFFFF),
			static_cast<int32_t>((bits >> 32) & 0xFFFF)
		};
		layer->set_cell(gpos, 0, tile->get_atlas_coords());
		try_foreground(tile, gpos);
	}
}

// digs every layer's tile at a single world grid position.
// returns true if at least one tile was dug.
void Draw::dig_gpos(const Vector2i &w_gpos) {
	static const Vector2i dug_atlas_coord{
		Tile::get_tile(Tile::DUG)->get_atlas_coords()
	};
	const TypedArray<TileMapLayer*> column_layers{ get_column_layers(stream_gpos_x) };
	TileMapLayer *background_layer{ Object::cast_to<TileMapLayer>(column_layers[Tile::BACKGROUND]) };

	for (int layer_i{ 0 }; layer_i < Tile::MAX_LAYER; ++layer_i) {
		TileMapLayer *layer{ layers[layer_i] };
		const Tile::Layer layer_e{ static_cast<Tile::Layer>(layer_i) };
		const Vector2i atlas_coords{ layer->get_cell_atlas_coords(w_gpos) };
		Ref<Tile> tile{ Tile::get_atlas_coord_tile(layer_e, atlas_coords) };

		if (tile == Ref<Tile>()) {
			continue;
		}

		const int64_t tile_i{ tile->tile };
		const DugAction dug_action{ tile_dug_action[tile_i] };

		if (dug_action == DugAction::PASS) {
			continue;
		}

		if (dug_action == DugAction::SET_DUG) {
			background_layer->set_cell(w_gpos, 0, dug_atlas_coord);
		}

		if (layer != background_layer) {
			layer->set_cell(w_gpos);
		}

		try_foreground(tile, w_gpos);
	}
}

void Draw::dig_rect(const Rect2i &w_rect) {
	const Vector2i rect_end{ w_rect.position + w_rect.size };

	for (int y{ w_rect.position.y }; y < rect_end.y; ++y) {
		for (int x{ w_rect.position.x }; x < rect_end.x; ++x) {
			dig_gpos(Vector2i{ x, y });
		}
	}
}

void Draw::try_foreground(Ref<Tile> base_tile, const Vector2i &w_gpos) {
	Ref<Tile> foreground_tile{ base_tile->get_foreground() };
	if (foreground_tile != Ref<Tile>()) {
		static TileMapLayer *foreground_layer{ layers[Tile::FOREGROUND] };
		Vector2i foreground_atlas_coords{ foreground_tile->get_atlas_coords() };
		foreground_layer->set_cell(w_gpos, 0, foreground_atlas_coords);
	}
}
