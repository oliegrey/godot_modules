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
		"Draw", D_METHOD("get_layer_at_gpos", "stream_gpos_x", "layer_i"),
		&Draw::get_layer_at_gpos
	);

	ClassDB::bind_static_method(
		"Draw", D_METHOD("is_layer_filled", "stream_gpos_x", "layer_i", "p_gpos"),
		&Draw::is_layer_filled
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

	ClassDB::bind_static_method("Draw", D_METHOD("rotate_columns", "slide_direction"), &rotate_columns);
}

void Draw::initialize(
	TypedArray<Array> p_stream_column_layers,
	const Vector2i segment_grid_size,
	const Vector2i stream_grid_size
) {
#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_MSG(stream_grid_size.x % 2 != 1, "segment_grid_size.x should be odd");
	ERR_FAIL_COND_MSG(stream_grid_size.y % 2 != 1, "segment_grid_size.y should be odd");
	ERR_FAIL_COND_MSG(m_segment_cell_count != 0, "Draw has already been initialized");
#endif
	Ref<Draw> draw;
	draw.instantiate(); // instance needed for tile maps

	ERR_FAIL_COND_MSG(segment_grid_size.x <= 0 || segment_grid_size.y <= 0, "segment_grid_size area == 0");
	m_segment_cell_count = segment_grid_size.x * segment_grid_size.y;
	m_segment_grid_size = segment_grid_size;
	m_stream_grid_size = stream_grid_size;

	SceneTree *tree = SceneTree::get_singleton();
	ERR_FAIL_NULL(tree);
	Node *gi = tree->get_root()->get_node_or_null(NodePath("/root/GI"));
	ERR_FAIL_NULL(gi);

	m_segment_size_x = m_segment_grid_size.x * Tile::BASE_SIZE;

	stream_column_layers.resize(p_stream_column_layers.size());
	stream_x_extent = (stream_column_layers.size() - 1) / 2;

	for (int column_i{ 0 }; column_i < p_stream_column_layers.size(); ++column_i) {
		Array stream_column{ p_stream_column_layers[column_i] };
		stream_column_layers[column_i].resize(stream_column.size());
		for (uint32_t k = 0; k < stream_column_layers[column_i].size(); ++k) {
			stream_column_layers[column_i][k] = nullptr;
		}
		const int stream_gpos_x = column_i - stream_x_extent;

		for (uint32_t tml_i{ 0 }; tml_i < stream_column_layers[column_i].size(); ++tml_i) {
			TileMapLayer *tm_layer{ Object::cast_to<TileMapLayer>(stream_column[tml_i]) };
			ERR_CONTINUE(tm_layer == nullptr);
			gi->add_child(tm_layer);
			tm_layer->set_position(Point2(stream_gpos_x * m_segment_size_x, 0));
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

bool Draw::is_layer_filled(int64_t stream_gpos_x, int layer_i, Vector2i p_gpos) {
	const LocalVector<TileMapLayer*> &column_layers{ get_column_layers_at_gpos(stream_gpos_x) };
	ERR_FAIL_COND_V_MSG(column_layers.is_empty(), false, vformat("no column at stream gpos %d", stream_gpos_x));
	return column_layers[layer_i]->get_cell_source_id(p_gpos) != -1;
}

TypedArray<TileMapLayer> Draw::_get_column_layers_at_gpos(const int64_t stream_gpos_x) {
	LocalVector<TileMapLayer*> column_layers{ get_column_layers_at_gpos(stream_gpos_x) };
	return column_layers.size() > 0 ? get_column_layers(column_layers) : TypedArray<TileMapLayer>();
}

LocalVector<TileMapLayer*> Draw::get_column_layers_at_gpos(const int64_t stream_gpos_x) {
	const real_t tml_stream_x{ static_cast<real_t>(stream_gpos_x) * m_segment_size_x };

	for (const LocalVector<TileMapLayer*> &column_layers : stream_column_layers) {
		if (column_layers.is_empty() || column_layers[0] == nullptr) {
			continue;
		}
		if (Math::is_equal_approx(column_layers[0]->get_position().x, tml_stream_x)) {
			return column_layers;
		}
	}
	return LocalVector<TileMapLayer*>();
}

void Draw::rotate_columns(int slide_direction) {
	if (slide_direction == 0) { return; }
	slide_direction = slide_direction > 0 ? 1 : -1;
	const int width{ m_stream_grid_size.x };

	LocalVector<LocalVector<TileMapLayer *>> columns;
	columns.resize(width);
	for (int i{ 0 }; i < width; ++i) {
		columns[i] = get_column_layers_at_gpos(i - stream_x_extent);
	}

	for (int i{ 0 }; i < width; ++i) {
		const int new_i{ (i - slide_direction + width) % width };
		const real_t new_x{ static_cast<real_t>((new_i - stream_x_extent) * m_segment_size_x) };

		for (TileMapLayer *tm_layer : columns[i]) {
			tm_layer->set_position(Point2{ new_x, tm_layer->get_position().y });
		}
	}
}

void Draw::segment(
	int64_t stream_gpos_x, int64_t p_seg, Ref<PCG> pcg, Ref<BitGrid2D> dug_bitgrid
) {
	const LocalVector<TileMapLayer*> column_layers{ get_column_layers_at_gpos(stream_gpos_x) };
	ERR_FAIL_COND_MSG(column_layers.is_empty(), vformat("no column at stream gpos %d", stream_gpos_x));
	TileMapLayer *background_layer{ Object::cast_to<TileMapLayer>(column_layers[Tile::BACKGROUND]) };
	TileMapLayer *foreground_layer{ Object::cast_to<TileMapLayer>(column_layers[Tile::FOREGROUND]) };

	for (int64_t bits : pcg->drawn_indexes) {
		if (bits == -1) { // end reached
			break;
		}

		const int64_t layer_seg_cell_i{ bits & 0xFFFF };
		const int64_t tile_i{ pcg->tile_data[layer_seg_cell_i] };
		if (tile_i == 255) {
			WARN_PRINT("sentinel tile included in drawn indexes while drawing segment");
			return;
		}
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

TileMapLayer *Draw::get_layer_at_gpos(int64_t stream_gpos_x, int64_t layer_i) {
	const LocalVector<TileMapLayer*> column_layers{ get_column_layers_at_gpos(stream_gpos_x) };
	ERR_FAIL_COND_V_MSG(column_layers.is_empty(), nullptr, vformat("no column at stream gpos %d", stream_gpos_x));
	ERR_FAIL_INDEX_V(layer_i, (int64_t)column_layers.size(), nullptr);
	return column_layers[layer_i];
}

void Draw::dig_gpos(const int stream_gpos_x, const Vector2i &p_gpos) {
	const LocalVector<TileMapLayer*> column_layers{ get_column_layers_at_gpos(stream_gpos_x) };
	ERR_FAIL_COND_MSG(column_layers.is_empty(), vformat("no column at stream gpos %d", stream_gpos_x));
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
	ERR_FAIL_COND_MSG(column_layers.is_empty(), vformat("no column at stream gpos %d", stream_gpos_x));
	set_gpos(column_layers, seg_gpos, tile_i);
}

void Draw::set_gpos(
	const LocalVector<TileMapLayer*> column_layers, Vector2i seg_gpos, int tile_i
) {
	ERR_FAIL_COND(column_layers.is_empty());
	Ref<Tile> tile{ Tile::get_tile(tile_i) };
	const int layer_i{ tile->layer };
	
	TileMapLayer *layer{ column_layers[layer_i] };
	layer->set_cell(seg_gpos, 0, tile->get_atlas_coords());

	TileMapLayer *foreground_layer{ column_layers[Tile::FOREGROUND] };
	add_foreground(foreground_layer, tile, seg_gpos);
};

void Draw::clear_gpos(const LocalVector<TileMapLayer*> column_layers, Vector2i seg_gpos) {
	ERR_FAIL_COND(column_layers.is_empty());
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
