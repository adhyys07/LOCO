#pragma once
#include "physics/shape2d.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

class SpatialHash {
public:
    float cell_size = 128.0f;

    void clear() { m_cells.clear(); m_large.clear(); }

    void insert(int id, const AABB2& b) {
        int x0, y0, x1, y1;
        cell_range(b, x0, y0, x1, y1);
        if (cell_count(x0, y0, x1, y1) > kMaxCells) { m_large.push_back(id); return; }
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                m_cells[key(x, y)].push_back(id);

    }

    void query(const AABB2& b, std::vector<int>& out) const {
        out.clear();
        if (++m_stamp == 0) {
            std::fill(m_seen.begin(), m_seen.end(), 0u);
            m_stamp = 1;
        }
        
        auto add = [&](int id) {
            if (id >= (int)m_seen.size()) m_seen.resize(id + 1, 0u);
            if (m_seen[id] != m_stamp) { m_seen[id] = m_stamp; out.push_back(id); }
        };
        for (int id : m_large) add(id);

        int x0, y0, x1, y1;
        cell_range(b, x0, y0, x1, y1);
        if (cell_count(x0, y0, x1, y1) > kMaxCells) {   // huge query: scan all
            for (const auto& kv : m_cells) for (int id : kv.second) add(id);
            return;
        }
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                auto it = m_cells.find(key(x, y));
                if (it != m_cells.end()) for (int id : it->second) add(id);
            }
    }

private:
    static constexpr int64_t kMaxCells = 64;

    static uint64_t key(int x, int y) {
        return ((uint64_t)(uint32_t)x << 32) | (uint32_t)y;
    }
    static int64_t cell_count(int x0, int y0, int x1, int y1) {
        return (int64_t)(x1 - x0 + 1) * (int64_t)(y1 - y0 + 1);
    }
    void cell_range(const AABB2& b, int& x0, int& y0, int& x1, int& y1) const {
        x0 = (int)std::floor(b.min.x / cell_size);
        y0 = (int)std::floor(b.min.y / cell_size);
        x1 = (int)std::floor(b.max.x / cell_size);
        y1 = (int)std::floor(b.max.y / cell_size);
    }

    std::unordered_map<uint64_t, std::vector<int>> m_cells;
    std::vector<int> m_large;
    mutable std::vector<uint32_t> m_seen;
    mutable uint32_t m_stamp = 0;
};
