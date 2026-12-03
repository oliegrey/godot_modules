#pragma once

#include "core/object/ref_counted.h"
#include "scene/2d/tile_map_layer.h"

class BitGrid2D;
class Tile;

class Draw : public RefCounted {
	GDCLASS(Draw, RefCounted);

private:
	inline static LocalVector<LocalVector<TileMapLayer*>> stream_column_layers;
	inline static Vector2i m_segment_grid_size;
	inline static Vector2i m_stream_grid_size;
	inline static int m_segment_cell_count;

private:
	static TypedArray<TileMapLayer> get_column_layers(
		const LocalVector<TileMapLayer *> &column_layers
	);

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


	static void segment(
		const int64_t stream_gpos_x,
		const int64_t w_seg,
		const PackedInt64Array &drawn_indexes,
		const PackedByteArray &tile_data,
		Ref<BitGrid2D> dug_bitgrid
	);

	static void dig_gpos(const Vector2i &w_gpos);
	static void dig_rect(const Rect2i &w_rect);

	static void try_foreground(Ref<Tile> base_tile, const Vector2i &w_gpos);
};
