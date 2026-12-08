#include "draw.h"

#include "modules/tile/tile.h"
#include "modules/bit_grid_2d/bit_grid_2d.h"
#include "modules/pcg/pcg.h"
#include "scene/main/scene_tree.h"
#include "scene/main/window.h"
#include "core/math/math_funcs.h"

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
		"Draw", D_METHOD("segment", "stream_gpos_x", "p_seg", "pcg", "dug_bitgrid"),
		&Draw::segment
	);
	ClassDB::bind_static_method(
		"Draw", D_METHOD("update_gpos", "stream_gpos_x", "seg_gpos", "tile_i"),
		&Draw::update_gpos
	);
	ClassDB::bind_static_method("Draw", D_METHOD("dig_gpos", "stream_gpos_x", "p_gpos"), &Draw::dig_gpos);
	ClassDB::bind_static_method("Draw", D_METHOD("dig_rect", "stream_gpos_x", "p_rect"), &Draw::dig_rect);
}

void Draw::initialize(
	TypedArray<Array> p_stream_column_layers,
	const Vector2i segment_grid_size,
	const Vector2i stream_grid_size
) {
	Ref<Draw> draw;
	draw.instantiate();

	ERR_FAIL_COND_MSG(segment_grid_size.x <= 0 || segment_grid_size.y <= 0, "segment_grid_size area == 0");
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

		for (uint32_t tml_i{ 0 }; tml_i < stream_column_layers[column_i].size(); ++tml_i) {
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
	static const real_t segment_size_x{ static_cast<real_t>(m_segment_grid_size.x * Tile::BASE_SIZE) };
	const real_t tml_stream_x{ static_cast<real_t>(stream_gpos_x) * segment_size_x };

	for (LocalVector<TileMapLayer*> column_layers : stream_column_layers) {
		real_t tml_global_position{ column_layers[0]->get_global_position().x };
		if (Math::is_equal_approx(tml_global_position, tml_stream_x)) {
			return column_layers;
		}
	}
	return LocalVector<TileMapLayer*>();
}

void Draw::segment(
	int64_t stream_gpos_x, int64_t p_seg, Ref<PCG> pcg, Ref<BitGrid2D> dug_bitgrid
) {
	const LocalVector<TileMapLayer*> column_layers{ get_column_layers_at_gpos(stream_gpos_x) };
	TileMapLayer *background_layer{ Object::cast_to<TileMapLayer>(column_layers[Tile::BACKGROUND]) };
	TileMapLayer *foreground_layer{ Object::cast_to<TileMapLayer>(column_layers[Tile::FOREGROUND]) };

	for (int64_t bits : pcg->drawn_indexes) {
		if (bits == -1) { // end reached
			break;
		}

		const int64_t layer_seg_cell_i{ bits & 0xFFFF };
		const int64_t tile_i{ pcg->tile_data[layer_seg_cell_i] };
		ERR_FAIL_COND(tile_i == 255);
		const int64_t layers_i{ layer_seg_cell_i / m_segment_cell_count };

		const int64_t seg_cell_i{ layer_seg_cell_i % m_segment_cell_count };
		const Vector2i seg_gpos{
			static_cast<int32_t>(seg_cell_i % m_segment_grid_size.x),
			static_cast<int32_t>(seg_cell_i / m_segment_grid_size.x)
		};

		if (
			dug_bitgrid->is_cell_i_set(layer_seg_cell_i % m_segment_cell_count)
			&& pcg->tile_data[layer_seg_cell_i] == 255 // nothing on interactable layer
		) {
			const Vector2i dug_atlas_coords{ Tile::get_tile(Tile::DUG)->get_atlas_coords() }; 
			const Vector2i gpos{
				static_cast<int32_t>((bits >> 16) & 0xFFFF),
				static_cast<int32_t>((bits >> 32) & 0xFFFF)
			};
			background_layer->set_cell(gpos, 0, dug_atlas_coords);
			continue;
		}

		ERR_FAIL_INDEX(layers_i, column_layers.size());
		TileMapLayer *layer{ Object::cast_to<TileMapLayer>(column_layers[layers_i]) };

		Ref<Tile> tile{ Tile::get_tile(tile_i) };

		const Vector2i gpos{
			static_cast<int32_t>((bits >> 16) & 0xFFFF),
			static_cast<int32_t>((bits >> 32) & 0xFFFF)
		};
		layer->set_cell(gpos, 0, tile->get_atlas_coords());
		add_foreground(foreground_layer, tile, gpos);
	}
}

void Draw::dig_gpos(const int stream_gpos_x, const Vector2i &p_gpos) {
	const LocalVector<TileMapLayer*> column_layers{ get_column_layers_at_gpos(stream_gpos_x) };
	clear_gpos(column_layers, p_gpos);
	set_gpos(column_layers, p_gpos, Tile::DUG);
}

void Draw::dig_rect(int stream_gpos_x, const Rect2i &p_rect) {
	const Vector2i rect_end{ p_rect.position + p_rect.size };
	for (int y{ p_rect.position.y }; y < rect_end.y; ++y) {
		for (int x{ p_rect.position.x }; x < rect_end.x; ++x) {
			dig_gpos(stream_gpos_x, Vector2i{ x, y });
		}
	}
}

void Draw::update_gpos(int stream_gpos_x, Vector2i seg_gpos, int tile_i) {
	const LocalVector<TileMapLayer*> column_layers{ get_column_layers_at_gpos(stream_gpos_x) };
	set_gpos(column_layers, seg_gpos, tile_i);
}

void Draw::set_gpos(
	const LocalVector<TileMapLayer*> column_layers, Vector2i seg_gpos, int tile_i
) {
	Ref<Tile> tile{ Tile::get_tile(tile_i) };
	const int layer_i{ tile->layer };
	
	TileMapLayer *layer{ column_layers[layer_i] };
	layer->set_cell(seg_gpos, 0, tile->get_atlas_coords());

	TileMapLayer *foreground_layer{ column_layers[Tile::FOREGROUND] };
	add_foreground(foreground_layer, tile, seg_gpos);
};

void Draw::clear_gpos(const LocalVector<TileMapLayer*> column_layers, Vector2i seg_gpos) {
	for (int layer_i{ 0 }; layer_i < Tile::MAX_LAYER; ++layer_i) {
		TileMapLayer *layer{ column_layers[layer_i] };
		layer->set_cell(seg_gpos);                                                                                                                                       
	}
}

void Draw::add_foreground(
	TileMapLayer *foreground_layer, Ref<Tile> base_tile, const Vector2i &p_gpos
) {
	Ref<Tile> foreground_tile{ base_tile->get_foreground() };
	if (foreground_tile != Ref<Tile>()) {
		Vector2i foreground_atlas_coords{ foreground_tile->get_atlas_coords() };
		foreground_layer->set_cell(p_gpos, 0, foreground_atlas_coords);
	}
}
