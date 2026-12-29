#pragma once
#include <array>
#include <compare>
#include <cstdint>
#include <map>

namespace ovirix {
constexpr int chunk_size=16;
struct BlockPos { int x=0,y=0,z=0; auto operator<=>(const BlockPos&) const = default; };
struct ChunkPos { int x=0,y=0,z=0; auto operator<=>(const ChunkPos&) const = default; };
enum class BlockId : std::uint8_t { air=0,grass=1,dirt=2,stone=3,wood=4,leaves=5 };
struct Material { bool opaque; bool solid; };
constexpr Material material(BlockId id) { return {id!=BlockId::air,id!=BlockId::air}; }
constexpr int floor_div(int n,int d=chunk_size) { int q=n/d,r=n%d;return q-(r<0); }
constexpr int local_coord(int n) { int r=n%chunk_size; return r<0?r+chunk_size:r; }
constexpr ChunkPos chunk_of(BlockPos p) { return {floor_div(p.x),floor_div(p.y),floor_div(p.z)}; }
constexpr BlockPos origin(ChunkPos p) { return {p.x*chunk_size,p.y*chunk_size,p.z*chunk_size}; }
struct Chunk {
    std::array<BlockId,chunk_size*chunk_size*chunk_size> blocks{};
    BlockId& at(int x,int y,int z) { return blocks[(y*chunk_size+z)*chunk_size+x]; }
    BlockId at(int x,int y,int z) const { return blocks[(y*chunk_size+z)*chunk_size+x]; }
};
static_assert(sizeof(Chunk)==4096);
struct World {
    std::map<ChunkPos,Chunk> chunks;
    std::map<ChunkPos,std::uint64_t> revisions;
    BlockId block(BlockPos p) const;
    void set(BlockPos p,BlockId id);
};
World make_static_world();
std::uint64_t world_fingerprint(const World&);
} // namespace ovirix
