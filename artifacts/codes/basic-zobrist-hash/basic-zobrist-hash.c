#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint64_t key;
  int32_t score;
  uint8_t depth;
  uint8_t flag;
} ZobristEntry;

// Contrasts full board vs bitboard hashing and incremental XOR state updates.
uint64_t zobrist_splitmix64(uint64_t *state) {
  *state += 0x9e3779b97f4a7c15ull;
  uint64_t z = *state;
  z = (z ^ (z >> 30u)) * 0xbf58476d1ce4e5b9ull;
  z = (z ^ (z >> 27u)) * 0x94d049bb133111ebull;
  return z ^ (z >> 31u);
}

void zobrist_init_tables(uint64_t *piece_sq, uint64_t castle[16],
                         uint64_t ep[8], uint64_t *side_key, uint64_t seed) {
  uint64_t st = seed;
  for (size_t i = 0; i < 6u * 64u; ++i)
    piece_sq[i] = zobrist_splitmix64(&st);
  for (size_t i = 0; i < 16u; ++i)
    castle[i] = zobrist_splitmix64(&st);
  for (size_t i = 0; i < 8u; ++i)
    ep[i] = zobrist_splitmix64(&st);
  *side_key = zobrist_splitmix64(&st);
}

uint64_t zobrist_hash_board_full(const uint8_t board[64],
                                 const uint64_t *piece_sq, uint32_t side,
                                 uint64_t side_key) {
  uint64_t h = side ? side_key : 0ull;
  for (size_t sq = 0; sq < 64u; ++sq) {
    uint8_t p = board[sq];
    if (p < 6u)
      h ^= piece_sq[(size_t)p * 64u + sq];
  }
  return h;
}

uint64_t zobrist_hash_board_occ(const uint8_t board[64], uint64_t occ,
                                const uint64_t *piece_sq) {
  uint64_t h = 0ull;
  while (occ != 0ull) {
    uint64_t lsb = occ & (0ull - occ);
    uint64_t x = lsb - 1ull;
    size_t sq = 0;
    while (x != 0ull) {
      x &= x - 1ull;
      sq++;
    }
    if (board[sq] < 6u)
      h ^= piece_sq[(size_t)board[sq] * 64u + sq];
    occ ^= lsb;
  }
  return h;
}

uint64_t zobrist_move_quiet(uint64_t hash, const uint64_t *piece_sq,
                            uint32_t piece, size_t from, size_t to,
                            uint64_t side_key) {
  size_t base = (size_t)piece * 64u;
  return hash ^ piece_sq[base + from] ^ piece_sq[base + to] ^ side_key;
}

uint64_t zobrist_move_capture(uint64_t hash, const uint64_t *piece_sq,
                              uint32_t attacker, uint32_t victim, size_t from,
                              size_t to, uint64_t side_key) {
  size_t abase = (size_t)attacker * 64u;
  size_t vbase = (size_t)victim * 64u;
  return hash ^ piece_sq[abase + from] ^ piece_sq[vbase + to] ^
         piece_sq[abase + to] ^ side_key;
}

uint64_t zobrist_update_castle(uint64_t hash, const uint64_t castle[16],
                               uint32_t old_rights, uint32_t new_rights) {
  return hash ^ castle[old_rights & 15u] ^ castle[new_rights & 15u];
}

uint64_t zobrist_update_ep(uint64_t hash, const uint64_t ep[8], int32_t old_f,
                           int32_t new_f) {
  if (old_f >= 0 && old_f < 8)
    hash ^= ep[old_f];
  if (new_f >= 0 && new_f < 8)
    hash ^= ep[new_f];
  return hash;
}

size_t zobrist_tt_index(uint64_t hash, size_t table_size) {
  return (size_t)(hash & (uint64_t)(table_size - 1u));
}

int32_t zobrist_tt_probe(const ZobristEntry *tt, size_t table_size,
                         uint64_t hash, uint8_t min_depth, int32_t *out_score) {
  const ZobristEntry *e = &tt[zobrist_tt_index(hash, table_size)];
  if (e->key == hash && e->depth >= min_depth) {
    *out_score = e->score;
    return 1;
  }
  return 0;
}

uint32_t zobrist_verify_incremental(uint64_t full_hash, uint64_t inc_hash) {
  return (uint32_t)(full_hash == inc_hash);
}

int main(int argc, char **argv) {
  uint64_t piece_sq[6u * 64u];
  uint64_t castle[16];
  uint64_t ep[8];
  uint64_t side_key = 0ull;
  uint8_t board[64];
  ZobristEntry tt[32];
  uint64_t seed = (uint64_t)(uint32_t)argc ^
                  ((uint64_t)(unsigned char)argv[0][0] << 8u);
  zobrist_init_tables(piece_sq, castle, ep, &side_key, seed);
  uint64_t occ = 0ull;
  for (size_t i = 0; i < 64u; ++i) {
    board[i] = (i % 7u == 0u) ? (uint8_t)(i % 6u) : 255u;
    if (board[i] < 6u)
      occ |= (1ull << i);
  }
  for (size_t i = 0; i < 32u; ++i)
    tt[i] = (ZobristEntry){0ull, 0, 0u, 0u};
  uint64_t h_full = zobrist_hash_board_full(board, piece_sq, 0u, side_key);
  uint64_t h_occ = zobrist_hash_board_occ(board, occ, piece_sq);
  uint64_t h_q = zobrist_move_quiet(h_full, piece_sq, 0u, 0u, 8u, side_key);
  board[0] = 255u;
  board[8] = 0u;
  uint64_t h_ref = zobrist_hash_board_full(board, piece_sq, 1u, side_key);
  uint32_t ok = zobrist_verify_incremental(h_ref, h_q);
  uint64_t h_c =
      zobrist_move_capture(h_q, piece_sq, 0u, 1u, 8u, 7u, side_key);
  h_c = zobrist_update_castle(h_c, castle, 15u, 3u);
  h_c = zobrist_update_ep(h_c, ep, -1, 4);
  tt[zobrist_tt_index(h_c, 32u)] = (ZobristEntry){h_c, 42, 4u, 1u};
  int32_t score = 0;
  int32_t hit = zobrist_tt_probe(tt, 32u, h_c, 3u, &score);
  uint64_t mix = h_full ^ h_occ ^ h_q ^ h_c ^ (uint64_t)ok ^
                 (uint64_t)(uint32_t)(score + hit);
  uint32_t sum = (uint32_t)(mix ^ (mix >> 32u)) ^ (uint32_t)(argv[0][0] == 0);
  return (int)(sum & 0x7fu);
}
