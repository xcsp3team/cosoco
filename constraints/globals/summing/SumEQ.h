#ifndef SUMEQ_H
#define SUMEQ_H

#include "Sum.h"
namespace Cosoco {

class SumWeightedEQ : public WeightedSum {
   public:
    SumWeightedEQ(vec<Variable *> &vars, vec<int> &coefs, long l);
    bool filter(Variable *x) override;
    // Checking
    bool isSatisfiedBy(vec<int> &tuple) override;
};


class SumSimpleEQ : public SimpleSum {
   public:
    SumSimpleEQ(vec<Variable *> &vars, long l);
    bool filter(Variable *x) override;
    // Checking
    bool isSatisfiedBy(vec<int> &tuple) override;
};
}   // namespace Cosoco

#endif /* SUMEQ_H */
