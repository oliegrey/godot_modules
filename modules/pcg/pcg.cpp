#include "pcg.h"
#include "modules/bit_grid_2d/bit_grid_2d.h"
#include "core/math/random_number_generator.h"

void PCG::_bind_methods() {
	ClassDB::bind_static_method(
		"PCG", D_METHOD("initialize", "segment_grid_size", "is_server"), &PCG::initialize
	);
	ClassDB::bind_static_method("PCG", D_METHOD("create", "w_seg"), &PCG::create);
	
	ClassDB::bind_method(D_METHOD("get_generative_occupancy"), &PCG::get_generative_occupancy);
	ClassDB::bind_method(D_METHOD("get_tile_data"), &PCG::get_tile_data);
	ClassDB::bind_method(D_METHOD("get_drawn_indexes"), &PCG::get_drawn_indexes);
	ClassDB::bind_method(D_METHOD("get_drawn_indexes_i"), &PCG::get_drawn_indexes_i);
	ClassDB::bind_method(D_METHOD("get_used_cell_count"), &PCG::get_used_cell_count);
	ClassDB::bind_method(D_METHOD("clear_occupancy"), &PCG::clear_occupancy);
	ClassDB::bind_method(D_METHOD("get_anchor_dist_data"), &PCG::get_anchor_dist_data);

	ClassDB::bind_method(D_METHOD("update_seg_gpos", "seg_gpos", "tile_i"), &PCG::update_seg_gpos);

	ClassDB::bind_method(
		D_METHOD("add_gpos_link", "seg_gpos", "linked_seg_gpos", "tile_i"), &PCG::add_gpos_link
	);
	ClassDB::bind_method(D_METHOD("get_gpos_link", "seg_gpos"), &PCG::get_gpos_link);

	ClassDB::bind_method(
		D_METHOD("add_cell_i", "layer_cell_i", "cell_i", "tile_i", "seg_gpos", "add_occupancy", "anchor_dist"),
		&PCG::add_cell_i,
		DEFVAL(true), DEFVAL(Vector2i())
	);
	ClassDB::bind_method(
		D_METHOD("add_gpos_tile", "layer_i", "tile_i", "seg_gpos", "add_occupancy", "tile_variation_rng"),
		&PCG::add_gpos_tile,
		DEFVAL(true), DEFVAL(Ref<RandomNumberGenerator>())
	);
	ClassDB::bind_method(
		D_METHOD("add_gpos_tiles", "layer_indexes", "tile_indexes", "seg_gpos", "add_occupancy", "tile_variation_rng"),
		&PCG::add_gpos_tiles,
		DEFVAL(true), DEFVAL(Ref<RandomNumberGenerator>())
	);
	ClassDB::bind_method(
		D_METHOD("add_tile_rect", "layer_i", "tile_i", "rect", "add_occupancy", "variation_rng"),
		&PCG::add_tile_rect,
		DEFVAL(true), DEFVAL(Ref<RandomNumberGenerator>())
	);
	ClassDB::bind_method(
		D_METHOD("add_tiles_rect", "layers_i", "tiles_i", "rect", "add_occupancy", "variation_rng"),
		&PCG::add_tiles_rect,
		DEFVAL(true), DEFVAL(Ref<RandomNumberGenerator>())
	);
	ClassDB::bind_method(
		D_METHOD("add_tile_ellipse", "layer_i", "tile_i", "seg_gpos", "g_size", "add_occupancy", "tile_variation_rng"),
		&PCG::add_tile_ellipse,
		DEFVAL(true), DEFVAL(Ref<RandomNumberGenerator>())
	);
	ClassDB::bind_method(
		D_METHOD("add_tiles_ellipse", "layer_indexes", "tile_indexes", "seg_gpos", "g_size", "add_occupancy", "tile_variation_rng"),
		&PCG::add_tiles_ellipse,
		DEFVAL(true), DEFVAL(Ref<RandomNumberGenerator>())
	);
	ClassDB::bind_method(
		D_METHOD("add_rand_agnostic_ellipse", "rng", "layer_i", "tile_i", "g_size", "count", "advance_bucket", "add_occupancy", "use_tile_variations"),
		&PCG::add_rand_agnostic_ellipse,
		DEFVAL(1), DEFVAL(Ref<SubgridProbe>()), DEFVAL(true), DEFVAL(false)
	);
	ClassDB::bind_method(
		D_METHOD("add_rand", "rng", "layer_i", "tile_i", "count", "advance_bucket", "add_occupancy", "use_tile_variations"),
		&PCG::add_rand,
		DEFVAL(1), DEFVAL(Ref<SubgridProbe>()), DEFVAL(true), DEFVAL(false)
	);
	ClassDB::bind_method(
		D_METHOD("add_row", "layer_indexes", "tile_indexes", "seg_gpos_y", "add_occupancy", "tile_variation_rng"),
		&PCG::add_row,
		DEFVAL(true), DEFVAL(Ref<RandomNumberGenerator>())
	);
	ClassDB::bind_method(
		D_METHOD("fill", "tile_i", "add_occupancy", "layer_i", "tile_variation_rng"),
		&PCG::fill,
		DEFVAL(255), DEFVAL(false), DEFVAL(-1), DEFVAL(Ref<RandomNumberGenerator>())
	);
	ClassDB::bind_method(
		D_METHOD("fill_unoccupied", "tile_i", "add_occupancy", "layer_i", "tile_variation_rng"),
		&PCG::fill_unoccupied,
		DEFVAL(255), DEFVAL(false), DEFVAL(-1), DEFVAL(Ref<RandomNumberGenerator>())
	);
	ClassDB::bind_method(
		D_METHOD("randi_range_exp", "rng", "max", "min"),
		&PCG::randi_range_exp,
		DEFVAL(0)
	);
	ClassDB::bind_method(D_METHOD("get_gpos_tile", "layer_i", "seg_gpos"), &PCG::get_gpos_tile);

	BIND_ENUM_CONSTANT(PICK_ONE);
	BIND_ENUM_CONSTANT(MIX);
}

void PCG::initialize(Vector2i segment_grid_size, bool is_server) {
	PCG::m_seg_grid_size = segment_grid_size;
	PCG::m_cell_count = segment_grid_size.x * segment_grid_size.y;
	PCG::m_is_server = is_server;
}

Ref<PCG> PCG::create(int w_seg) {
	ERR_FAIL_COND_V_MSG(
		m_seg_grid_size.x <= 0, Ref<PCG>(),
		"segment grid size.x not set, likely forgot to use setup method before create"
	);

	Ref<PCG> pcg;
	pcg.instantiate();
	pcg->m_w_seg_y = w_seg * m_seg_grid_size.y;
	pcg->generative_occupancy = BitGrid2D::create(m_seg_grid_size);
	constexpr int64_t layer_count{ Tile::MAX_LAYER };
	pcg->tile_data.resize(layer_count * m_cell_count);
	pcg->tile_data.fill(255);
	pcg->anchor_dist_data.resize(layer_count * m_cell_count);
	pcg->anchor_dist_data.fill(0);
	if (!m_is_server) {
		pcg->drawn_indexes.resize(m_cell_count * layer_count);
		pcg->drawn_indexes.fill(-1);
	}
	return pcg;
}

int PCG::get_layer_offset(int layer_i) {
	return layer_i * m_cell_count;
}

Ref<BitGrid2D> PCG::get_generative_occupancy() const {
	return generative_occupancy;
}

PackedByteArray PCG::get_anchor_dist_data() const {
	return anchor_dist_data;
}

void PCG::clear_occupancy() const {
	generative_occupancy->clear();
}

Vector2i PCG::to_world(Vector2i seg_gpos) {
	seg_gpos.y += m_w_seg_y;
	return seg_gpos;
}

int PCG::get_layer_cell_i(int layer_offset, Vector2i seg_gpos) {
	return layer_offset + seg_gpos.y * m_seg_grid_size.x + seg_gpos.x;
}

int PCG::get_cell_i(Vector2i seg_gpos) {
	return seg_gpos.y * m_seg_grid_size.x + seg_gpos.x;
}

void PCG::update_seg_gpos(Vector2i seg_gpos, int tile_i) {
	int layer_i{ Tile::get_tile(tile_i)->layer };
	add_gpos_tile(layer_i, tile_i, seg_gpos, false); // overwrites for layer in gpos
}

void PCG::add_tile_data(int layer_cell_i, int tile_i) {
	tile_data.set(layer_cell_i, tile_i);
}

uint8_t PCG::get_anchor_dist_bits(Vector2i dist) const {
	return (dist.x & 0xF) | ((dist.y & 0xF) << 4);
}

void PCG::add_anchor_dist(int layer_cell_i, Vector2i dist) {
	anchor_dist_data.set(layer_cell_i, get_anchor_dist_bits(dist));
}

int PCG::get_anchor_cell(int layer_cell_i) const {
	uint8_t anchor_bits{ anchor_dist_data[layer_cell_i] };
	Vector2i anchor_dist{ anchor_bits & 0xF, anchor_bits >> 4 & 0xF };
	layer_cell_i -= anchor_dist.x + anchor_dist.y * m_seg_grid_size.x;
	return layer_cell_i;
}

void PCG::add_generative_occupancy(int cell_i) {
	generative_occupancy->set_cell_i(cell_i);
	used_cell_count += 1;
}

void PCG::add_drawn_index(int layer_cell_i, Vector2i seg_gpos) {
	Vector2i w_gpos{ to_world(seg_gpos) };
	drawn_indexes.set( // TileMapLayer is 2 byte coordinates
		drawn_indexes_i,
		layer_cell_i | w_gpos.x << 16 | static_cast<int64_t>(w_gpos.y) << 32
	);
	drawn_indexes_i += 1;
}

void PCG::add_gpos_link(Vector2i seg_gpos, Vector2i linked_seg_gpos, uint64_t tile_i) {
#ifdef DEBUG_ENABLED
	ERR_FAIL_COND_MSG(!is_vector2i_1byte(seg_gpos.x, seg_gpos.y),
			vformat("add_gpos_link: seg_gpos %s out of 0..255 range.", seg_gpos));
	ERR_FAIL_COND_MSG(!is_vector2i_1byte(linked_seg_gpos.x, linked_seg_gpos.y),
			vformat("add_gpos_link: linked_seg_gpos %s out of 0..255 range.", linked_seg_gpos));
	ERR_FAIL_COND_MSG(tile_i >= 256,
			vformat("add_gpos_link: tile_i %d must be < 256.", (int64_t)tile_i));
#endif
	gpos_links.emplace_back(
		std::pair<uint16_t, uint32_t>(
			(seg_gpos.x & 0xFF) | (seg_gpos.y & 0xFF) << 8,
			(linked_seg_gpos.x & 0xFF) | (linked_seg_gpos.y & 0xFF) << 8 | (tile_i & 0xFF) << 16
		)
	);
}

Vector3i PCG::get_gpos_link(Vector2i seg_gpos) {
	const uint16_t key{ static_cast<uint16_t>((seg_gpos.x & 0xFF) | ((seg_gpos.y & 0xFF) << 8)) };

	for (const std::pair<uint16_t, uint32_t> gpos_link : gpos_links) {
		if (gpos_link.first == key) {
			uint32_t link{ gpos_link.second };
			return Vector3i(link & 0xFF, (link >> 8) & 0xFF, (link >> 16) & 0xFF);
		}
	}
	return Vector3i(-1, -1, -1);
}

void PCG::add_cell_i(
	int layer_cell_i,
	int cell_i,
	int tile_i,
	const Vector2i& seg_gpos,
	bool add_occupancy,
	const Vector2i &anchor_dist
) {
	if (tile_i < 0 || tile_i >= Tile::MAX_TILE) {
		return;
	}
	add_tile_data(layer_cell_i, tile_i);
	add_anchor_dist(layer_cell_i, anchor_dist);
	if (add_occupancy) { add_generative_occupancy(cell_i); }
	if (!m_is_server && anchor_dist == Vector2i(0, 0)) { add_drawn_index(layer_cell_i, seg_gpos); }
}

void PCG::add_gpos_tile(
	int layer_i,
	int tile_i,
	const Vector2i &seg_gpos,
	bool add_occupancy,
	Ref<RandomNumberGenerator> tile_variation_rng
) {
	_add_gpos_tile(get_layer_offset(layer_i), tile_i, seg_gpos, add_occupancy, tile_variation_rng);
}

// agnostic to whether tile is occupied
void PCG::_add_gpos_tile(
	int layer_offset,
	int tile_i,
	const Vector2i &seg_gpos,
	bool add_occupancy,
	Ref<RandomNumberGenerator> tile_variation_rng
) {
	if (tile_variation_rng != Ref<RandomNumberGenerator>()) {
		tile_i = Tile::get_variation_i(tile_variation_rng, tile_i);
	}
	Vector2i tile_g_size{ Tile::get_tile_size(tile_i) };
	int anchor_cell_i{ get_cell_i(seg_gpos) };
	for (int y{ 0 }; y < tile_g_size.y; ++y) {
		for (int x{ 0 }; x < tile_g_size.x; ++x) {
			Vector2i anchor_dist{ x, y };
			const int tile_cell{ anchor_cell_i + x + y * m_seg_grid_size.x };
			const int layer_tile_cell{ layer_offset + tile_cell };
			add_cell_i(layer_tile_cell, tile_cell, tile_i, seg_gpos, add_occupancy, anchor_dist);
		}
	}
}

void PCG::add_gpos_tiles(
	const PackedInt32Array &layer_indexes,
	const PackedInt32Array &tile_indexes,
	const Vector2i &seg_gpos,
	bool add_occupancy,
	Ref<RandomNumberGenerator> tile_variation_rng
) {
	for (int i{ 0 }; i < tile_indexes.size(); ++i) {
		add_gpos_tile(
			layer_indexes[i],
			tile_indexes[i],
			seg_gpos,
			add_occupancy,
			tile_variation_rng
		);
	}
}

void PCG::add_row(
	const PackedInt32Array &layer_indexes,
	const PackedInt32Array &tile_indexes,
	int seg_gpos_y,
	bool add_occupancy,
	Ref<RandomNumberGenerator> tile_variation_rng
) {
	for (int i{ 0 }; i < layer_indexes.size(); ++i) {
		int tile_i{ tile_indexes[i] };
		int layer_offset{ get_layer_offset(layer_indexes[i]) };

		for (int seg_gpos_x{ 0 }; seg_gpos_x < m_seg_grid_size.x; ++seg_gpos_x) {
			const Vector2i gpos{ Vector2i(seg_gpos_x, seg_gpos_y) };
			_add_gpos_tile(layer_offset, tile_i, gpos, add_occupancy, tile_variation_rng);
		}
	}
}

void PCG::add_tile_rect(
	int layer_i,
	int tile_i,
	const Rect2i& rect,
	bool add_occupancy,
	Ref<RandomNumberGenerator> variation_rng
) {
	const int layer_offset{ get_layer_offset(layer_i) };
	for (int y{ 0 }; y < rect.size.y; ++y) {
		for (int x{ 0 }; x < rect.size.x; ++x) {
			const Vector2i gpos{ rect.position + Vector2i(x, y) };
			_add_gpos_tile(layer_offset, tile_i, gpos, add_occupancy, variation_rng);
		}
	}
}

void PCG::add_tiles_rect(
	const PackedInt32Array &layers_i,
	const PackedInt32Array &tiles_i,
	const Rect2i& rect,
	bool add_occupancy,
	Ref<RandomNumberGenerator> variation_rng
) {
	for (int i{ 0 }; i < tiles_i.size(); ++i) {
		add_tile_rect(layers_i[i], tiles_i[i], rect, add_occupancy, variation_rng);
	}
}

void PCG::add_tile_ellipse(
	int layer_i,
	int tile_i,
	const Vector2i &seg_gpos,
	const Vector2i &g_size,
	bool add_occupancy,
	Ref<RandomNumberGenerator> tile_variation_rng
) {
	const int layer_offset{ get_layer_offset(layer_i) };
	const float rx{ g_size.x / 2.0f };
	const float ry{ g_size.y / 2.0f };
	const float cx{ (g_size.x - 1) / 2.0f };
	const float cy{ (g_size.y - 1) / 2.0f };
	for (int y{ 0 }; y < g_size.y; ++y) {
		for (int x{ 0 }; x < g_size.x; ++x) {
			const float dx{ (x - cx) / rx };
			const float dy{ (y - cy) / ry };
			if (Math::abs(dx) + Math::abs(dy) > 1.0f) {
				continue;
			}
			const Vector2i gpos{ seg_gpos + Vector2i(x, y) };
			if (
				gpos.x >= m_seg_grid_size.x ||
				gpos.y >= m_seg_grid_size.y ||
				gpos.x < 0 ||
				gpos.y < 0
			) {
				continue;
			}
			_add_gpos_tile(layer_offset, tile_i, gpos, add_occupancy, tile_variation_rng);
		}
	}
}

void PCG::add_tiles_ellipse(
	const PackedInt32Array &layer_indexes,
	const PackedInt32Array &tile_indexes,
	const Vector2i &seg_gpos,
	const Vector2i &g_size,
	bool add_occupancy,
	Ref<RandomNumberGenerator> tile_variation_rng
) {
	for (int i{ 0 }; i < tile_indexes.size(); ++i) {
		const int tile_i{ tile_indexes[i] };
		const int layer_i{layer_indexes[i] };
		add_tile_ellipse(layer_i, tile_i, seg_gpos, g_size, add_occupancy, tile_variation_rng);
	}
}

int PCG::add_rand_agnostic_ellipse(
	Ref<RandomNumberGenerator> rng,
	int layer_i,
	int tile_i,
	Vector2i g_size,
	int count,
	Ref<SubgridProbe> advance_bucket,
	bool add_occupancy,
	bool use_tile_variations
) {
	const int layer_offset{ get_layer_offset(layer_i) };

	int total_set{ 0 };
	if (g_size.x <= 0 || g_size.y <= 0) {
		return total_set;
	}

	const float rx{ g_size.x * 0.5f };
	const float ry{ g_size.y * 0.5f };
	const float cx{ (g_size.x - 1) * 0.5f };
	const float cy{ (g_size.y - 1) * 0.5f };

	for (int i{ 0 }; i < count; ++i) {
		Vector2i rand_origin_gpos = generative_occupancy->find_rand_gpos_ranged_in_state(
			rng,
			Vector2i(0, m_seg_grid_size.y),
			Vector2i(0, m_seg_grid_size.x)
		);
		rand_origin_gpos -= g_size / 2;

		const int local_y0{ MAX(0, -rand_origin_gpos.y) };
		const int local_y1{ MIN(g_size.y, m_seg_grid_size.y - rand_origin_gpos.y) };
		const int local_x0{ MAX(0, -rand_origin_gpos.x) };
		const int local_x1{ MIN(g_size.x, m_seg_grid_size.x - rand_origin_gpos.x) };

		if (local_y0 >= local_y1 || local_x0 >= local_x1) {
			return total_set;
		}

		const bool has_bucket{ advance_bucket.is_valid() };

		for (int y{ local_y0 }; y < local_y1; ++y) {
			const float dy{ (y - cy) / ry };
			const float dy_abs{ Math::abs(dy) };
			if (dy_abs > 1.0f) {
				continue;
			}
			const float half_span{ rx * (1.0f - dy_abs) };
			int x_lo{ (int)Math::ceil(cx - half_span) };
			int x_hi{ (int)Math::floor(cx + half_span) }; // inclusive

			x_lo = MAX(x_lo, local_x0);
			x_hi = MIN(x_hi, local_x1 - 1);

			if (x_lo > x_hi) {
				continue;
			}

			const int row_y{ rand_origin_gpos.y + y };

			for (int x{ x_lo }; x <= x_hi; ++x) {

				const Vector2i gpos{ rand_origin_gpos.x + x, row_y };

				if (!generative_occupancy->is_gpos_set(gpos)) {

					Ref<RandomNumberGenerator> tile_variation_rng{
						use_tile_variations ? rng : Ref<RandomNumberGenerator>()
					};
					_add_gpos_tile(
						layer_offset, tile_i, gpos, add_occupancy, tile_variation_rng
					);
					if (has_bucket) {
						advance_bucket->advance_gpos_bucketing(gpos);
					}
					total_set += 1;
				}
			}
		}
	}
	
	return total_set;
}

void PCG::add_rand(
	Ref<RandomNumberGenerator> rng,
	int layer_i,
	int tile_i,
	int count,
	Ref<SubgridProbe> advance_bucket,
	bool add_occupancy,
	bool use_tile_variations
) {
	const int layer_offset{ get_layer_offset(layer_i) };
	const bool has_bucket{ advance_bucket != Ref<SubgridProbe>() };
	int tile_v_i{ tile_i };
	Vector2i g_size{ Tile::get_tile_size(tile_v_i) };

	for (int i{ 0 }; i < count; ++i) {
		if (use_tile_variations) {
			tile_v_i = Tile::get_variation_i(rng, tile_i);
			g_size = Tile::get_tile_size(tile_v_i);
		}
		
		const int start_cell{ rng->randi_range(0, m_cell_count - 1) };
		const int end_cell{ start_cell == 0 ? m_cell_count - 1 : start_cell - 1 };
		const int cell{ generative_occupancy->find_area_in_grid(g_size, start_cell, end_cell) };
		if (cell == -1) {
			return;
		}

		Vector2i gpos{ cell % m_seg_grid_size.x, cell / m_seg_grid_size.x };
		Ref<RandomNumberGenerator> tile_variation_rng{
			use_tile_variations ? rng : Ref<RandomNumberGenerator>()
		};
		
		_add_gpos_tile(layer_offset, tile_v_i, gpos, add_occupancy, tile_variation_rng); // dont pass rng because tile variation already applied

		if (has_bucket) {
			advance_bucket->advance_gpos_bucketing(gpos);
		}
	}
}

void PCG::fill(
	int tile_i, bool add_occupancy, int layer_i, Ref<RandomNumberGenerator> tile_variation_rng
) {
	if (tile_variation_rng != Ref<RandomNumberGenerator>()) {
		add_tile_rect(
			layer_i,
			tile_i,
			Rect2i{ Vector2i{ 0, 0 }, m_seg_grid_size },
			add_occupancy,
			tile_variation_rng
		);
	}
	else {
		if (add_occupancy) { generative_occupancy->fill(); }
		if (!m_is_server) {
			const int layer_offset{ get_layer_offset(layer_i) };
			ERR_FAIL_COND_MSG(layer_offset < 0, "layer_offset is required for client");
			for (int x{ 0 }; x < m_seg_grid_size.x; ++x) {
				for (int y{ 0 }; y < m_seg_grid_size.y; ++y) {
					Vector2i gpos{ Vector2i(x, y) };
					int layer_cell_i{ get_layer_cell_i(layer_offset, gpos) };
					add_drawn_index(layer_cell_i, gpos);
					add_tile_data(layer_cell_i, tile_i);
				}
			}
		}
	}
}

void PCG::fill_unoccupied(
	int tile_i, bool add_occupancy, int layer_i, Ref<RandomNumberGenerator> tile_variation_rng
) {
	const int layer_offset{ get_layer_offset(layer_i) };
	for (int x{ 0 }; x < m_seg_grid_size.x; ++x) {
		for (int y{ 0 }; y < m_seg_grid_size.y; ++y) {
			Vector2i gpos{ Vector2i(x, y) };
			if (!generative_occupancy->is_gpos_set(gpos)) {
				_add_gpos_tile(
					layer_offset, tile_i, gpos, add_occupancy, tile_variation_rng
				);
			}
		}
	}
}

int PCG::randi_range_exp(Ref<RandomNumberGenerator> rng, int max, int min) {
	int range = max - min;
	int n = 0;

	while (rng->randf() < 0.5) {
		n++;
		if (n > range) {
			n = 0;
			break;
		}
	}

	return min + n;
}

void PCG::rand_fill_rect(
	Ref<RandomNumberGenerator> rng,
	Fill fill_type,
	LocalVector<Ref<Tile>> tiles, 
	Rect2i rect,
	bool skip_dirt
) {
	if (tiles.size() == 1) {
		add_tile_rect(tiles[0]->layer, tiles[0]->tile, rect, true, rng);
	}
	else if (fill_type == Fill::MIX) {
		for (int y{ 0 }; y < rect.size.y; ++y) {
			for (int x{ 0 }; x < rect.size.x; ++x) {
				const int rand_i{ rng->randi_range(0, tiles.size() - 1) };
				Ref<Tile> tile{ tiles[rand_i] };
				if (skip_dirt && tile->tile == Tile::DIRT) {
					continue;
				}
				const Vector2i gpos{ rect.position + Vector2i{ x, y } };
				_add_gpos_tile(tile->layer * m_cell_count, tile->tile, gpos, true, rng);
			}
		}
	}
	else if (fill_type == Fill::PICK_ONE) {
		const int rand_i{ rng->randi_range(0, tiles.size() - 1) };
		Ref<Tile> tile{ tiles[rand_i] };
		if (skip_dirt && tile->tile == Tile::DIRT) {
			return;
		}
		add_tile_rect(tile->layer, tile->tile, rect, true, rng);
	}
}

// Returns the tile index at the gpos for a layer, or 255 if empty or out of range.
int PCG::get_gpos_tile(int layer_i, const Vector2i &seg_gpos) const {
	if (
		seg_gpos.x < 0 || seg_gpos.y < 0 ||
		seg_gpos.x >= m_seg_grid_size.x || seg_gpos.y >= m_seg_grid_size.y
	) {
		return 255;
	}
	const int layer_offset{ get_layer_offset(layer_i) };
	const int layer_cell_i{ layer_offset + seg_gpos.y * m_seg_grid_size.x + seg_gpos.x };
	if (layer_offset < 0 || layer_cell_i >= tile_data.size()) {
		return 255;
	}
	return tile_data[layer_cell_i];
}
