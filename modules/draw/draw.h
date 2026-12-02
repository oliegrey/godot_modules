#pragma once

#include "core/object/ref_counted.h"
#include "scene/2d/tile_map_layer.h"

class BitGrid2D;
class Tile;

class Draw : public RefCounted {
	GDCLASS(Draw, RefCounted);

public:
	enum DugAction { SET_DUG, DELETE, PASS };

private:
	inline static LocalVector<DugAction> tile_dug_action;
	inline static LocalVector<TypedArray<TileMapLayer*>> stream_column_layers;
	inline static Vector2i grid_size;
	inline static int cell_count;

protected:
	static void _bind_methods();

public:
	static Ref<Draw> initialize(
		const TypedArray<Array> &_layers, const Vector2i _grid_size
	);

	static TypedArray<TileMapLayer*> get_column_layers(const int64_t stream_gpos_x);

	void segment(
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

VARIANT_ENUM_CAST(Draw::DugAction);
