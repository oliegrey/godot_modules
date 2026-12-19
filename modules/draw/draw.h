#pragma once

#include "core/object/ref_counted.h"
#include "scene/2d/tile_map_layer.h"

class BitGrid2D;
class Tile;
class PCG;

class Draw : public RefCounted {
	GDCLASS(Draw, RefCounted);

private:
	inline static LocalVector<LocalVector<TileMapLayer*>> stream_column_layers;
	inline static Vector2i m_segment_grid_size;
	inline static Vector2i m_stream_grid_size;
	inline static int m_segment_cell_count;
	inline static int stream_x_extent;
	inline static int m_segment_size_x;

private:
	static TypedArray<TileMapLayer> get_column_layers(
		const LocalVector<TileMapLayer *> &column_layers
	);
	static void set_gpos(const LocalVector<TileMapLayer*> column_layers, Vector2i seg_gpos, int tile_i);
	static void clear_gpos(const LocalVector<TileMapLayer*> column_layers, Vector2i seg_gpos);

protected:
	static void _bind_methods();

public:
	static void initialize(
		TypedArray<Array> p_stream_column_layers,
		const Vector2i m_segment_grid_size,
		const Vector2i m_stream_grid_size
	);

	static TypedArray<Array> get_stream_column_layers();
	static TypedArray<TileMapLayer> _get_column_layers_at_gpos(const int64_t stream_gpos_x);
	static LocalVector<TileMapLayer*> get_column_layers_at_gpos(const int64_t stream_gpos_x);

	static bool is_layer_filled(int64_t stream_gpos_x, int layer_i, Vector2i p_gpos);

	static void rotate_columns(int direction);

	static void segment(
		int64_t stream_gpos_x, int64_t p_seg, Ref<PCG> pcg, Ref<BitGrid2D> dug_bitgrid
	);
	static TileMapLayer *get_layer_at_gpos(int64_t stream_gpos_x, int64_t layer_i);

	static void dig_gpos(int stream_gpos_x, const Vector2i &p_gpos);
	static void dig_rect(int stream_gpos_x, const Rect2i &p_rect);

	static void update_gpos(int stream_gpos_x, Vector2i seg_gpos, int tile_i);

	static void add_foreground(
		TileMapLayer *foreground_layer, Ref<Tile> base_tile, const Vector2i &p_gpos
	);
};
