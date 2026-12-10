#ifndef MINIMUMCONSTANTGE_H
#define MINIMUMCONSTANTGE_H

#include "MinimumConstant.h"
#include "mtl/Vec.h"

namespace Cosoco {
class MinimumConstantGE : public MinimumConstant {
   protected:
    bool done;   // TODO transform and use entail...
   public:
    MinimumConstantGE(vec<Variable *> &vars, int kk) : MinimumConstant(vars, kk), done(false) { }


    bool filter(Variable *dummy) override;
    bool isSatisfiedBy(vec<int> &tuple) override;
};
}   // namespace Cosoco


#endif /* MAXIMUMCONSTANTGE_H */
