//
// Created by audemard on 10/12/2015.
//

#ifndef COSOCO_EXACTLYK_H
#define COSOCO_EXACTLYK_H

#include <constraints/globals/GlobalConstraint.h>

namespace Cosoco {

class ExactlyK : public GlobalConstraint {
    int      k;
    int      value;
    int      nbGuaranteedOccurrences = 0, nbPossibleOccurrences = 0;
    vec<int> valueToidv;

   public:
    ExactlyK(Problem &p, vec<Variable *> &vars, int k, int val);

    // Filtering method, return false if a conflict occurs
    bool filter(Variable *x) override;
    bool isResponsibleForConflict(int posx) override;
    // Checking
    bool isSatisfiedBy(vec<int> &tuple) override;

    bool isCorrectlyDefined() override;
};
}   // namespace Cosoco


#endif   // COSOCO_EXACTLYK_H
