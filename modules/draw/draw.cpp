#include "draw.h"

#include "modules/tile/tile.h"
#include "modules/bit_grid_2d/bit_grid_2d.h"

void Draw::_bind_methods() {
	ClassDB::bind_static_method(
		"Draw", D_METHOD("initialize", "stream_column_layers", "grid_size", "_tile_dug_action"),
		&Draw::initialize
	);

	ClassDB::bind_static_method(
		"Draw", D_METHOD("segment", "w_seg", "drawn_indexes", "tile_data", "bitgrid"),
		&Draw::segment
	);
	ClassDB::bind_static_method("Draw", D_METHOD("dig_gpos", "w_gpos"), &Draw::dig_gpos);
	ClassDB::bind_static_method("Draw", D_METHOD("dig_rect", "w_rect"), &Draw::dig_rect);

	ClassDB::bind_static_method(
		"Draw",
		D_METHOD("get_column_layers", "stream_gpos_x"),
		&Draw::get_column_layers
	);

	BIND_ENUM_CONSTANT(SET_DUG);
	BIND_ENUM_CONSTANT(DELETE);
	BIND_ENUM_CONSTANT(PASS);
}

Ref<Draw> Draw::initialize(
	const TypedArray<Array> &_stream_column_layers, const Vector2i _grid_size
) {
	Ref<Draw> draw;
	draw.instantiate();

	ERR_FAIL_COND_V_MSG(_stream_column_layers.is_empty(), Ref<Draw>(), "_stream_column_layers is empty");
	ERR_FAIL_COND_V_MSG(_grid_size.x <= 0 && _grid_size.y <= 0, Ref<Draw>(), "_grid_size area equals zero");

	draw->stream_column_layers.resize(_stream_column_layers.size());
	for (int i{ 0 }; i < _stream_column_layers.size(); i++) {
		const Array &column_layers{ _stream_column_layers[i] };
		for (int j{ 0 }; j < column_layers.size(); ++j) {
			draw->stream_column_layers[i].push_back(
				Object::cast_to<TileMapLayer>(column_layers[j])
			);
		}
	}
	draw->cell_count = _grid_size.x * _grid_size.y;
	draw->grid_size = _grid_size;
	return draw;
}

TypedArray<TileMapLayer*> Draw::get_column_layers(const int64_t stream_gpos_x) {
	for (TypedArray<TileMapLayer*> column_layers : stream_column_layers) {
		TileMapLayer* tm_layer{ Object::cast_to<TileMapLayer>(column_layers[0]) };
		if (tm_layer->get_global_position().x / grid_size.x == stream_gpos_x) {
			return column_layers;
		}
	}
	return TypedArray<TileMapLayer>();
}

void Draw::segment(
	const int64_t stream_gpos_x,
	const int64_t w_seg,
	const PackedInt64Array &drawn_indexes,
	const PackedByteArray &tile_data,
	Ref<BitGrid2D> dug_bitgrid
) {
	const TypedArray<TileMapLayer*> column_layers{ get_column_layers(stream_gpos_x) };
	TileMapLayer *background_layer{ Object::cast_to<TileMapLayer>(column_layers[Tile::BACKGROUND]) };

	for (int64_t bits : drawn_indexes) {
		if (bits == -1) { // end reached
			break;
		}

		const int64_t seg_cell_i{ bits & 0xFFFF };
		const int64_t tile_i{ tile_data[seg_cell_i] };
		const int64_t layers_i{ seg_cell_i / cell_count };

		if (dug_bitgrid->is_cell_i_set(seg_cell_i % cell_count)) {
			const DugAction dug_action{ tile_dug_action[tile_i] };

			if (dug_action == DugAction::SET_DUG) {
				const Vector2i dug_atlas_coords{ Tile::get_tile(Tile::DUG)->get_atlas_coords() }; 
				const Vector2i gpos{
					static_cast<int32_t>((bits >> 16) & 0xFFFF),
					static_cast<int32_t>((bits >> 32) & 0xFFFF)
				};
				background_layer->set_cell(gpos, 0, dug_atlas_coords);
			}

			if (dug_action != DugAction::PASS) {
				continue;
			}
		}

		ERR_FAIL_INDEX(layers_i, column_layers.size());
		TileMapLayer *layer{ Object::cast_to<TileMapLayer>(column_layers[seg_cell_i / cell_count]) };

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
