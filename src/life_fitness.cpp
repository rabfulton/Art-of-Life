#include "life_lab.hpp"
#include <algorithm>
#include <unordered_set>
#include <unordered_map>

namespace al {
LifeResult scoreLife(const std::vector<Particle>& cells,const EcologyStats& stats) {
    LifeResult result; result.buds=stats.propagules; result.living=static_cast<unsigned>(cells.size());
    result.saturated=stats.capacityHits>0;
    const auto index=indexCells(cells);
    std::unordered_set<unsigned> reproduced,successful;
    for (const auto& c:cells) {
        result.reserves+=c.energy; result.generation=std::max(result.generation,c.organismGeneration);
        if (c.organismGeneration>=2) reproduced.insert(c.organismParent);
        if (!c.germline || !c.organismGeneration) continue;
        std::vector<const Particle*> queue{&c}; std::unordered_set<unsigned> seen{c.id}; double reserve=c.energy;
        for (unsigned cursor=0;cursor<queue.size();++cursor) for (auto id:queue[cursor]->bonds) {
            const auto found=index.find(id);
            if (found==index.end()) continue;
            const auto* q=found->second;
            if (q->organism!=c.organism || std::find(q->bonds.begin(),q->bonds.end(),queue[cursor]->id)==q->bonds.end() || !seen.insert(id).second) continue;
            queue.push_back(q); reserve+=q->energy;
        }
        if (queue.size()>=4 && reserve/queue.size()>.1) successful.insert(c.organism);
    }
    result.successful=static_cast<unsigned>(successful.size());
    for (auto id:successful) result.reproductive+=reproduced.contains(id);
    result.fitness=result.saturated ? -1 : result.successful+.1*result.reproductive+.02*result.buds+.0001*result.reserves;
    return result;
}
}
