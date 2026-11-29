#ifndef COSOCO_EXACTLYKVARIABLE_H
#define COSOCO_EXACTLYKVARIABLE_H

#include <constraints/globals/GlobalConstraint.h>

namespace Cosoco {

class ExactlyKVariable : public GlobalConstraint {
    vec<Variable *> list;   // Put list in a dedicated array (do not use scope)
    Variable       *k;
    int             value;
    int             positionOfKInList;   // -1 if not present
    int             nbGuaranteedOccurrences = 0, nbPossibleOccurrences = 0;

   public:
    ExactlyKVariable(Problem &p, vec<Variable *> &vars, Variable *k, int val);

    // Filtering method, return false if a conflict occurs
    bool filter(Variable *dummy) override;
    bool isResponsibleForConflict(int posx) override;
    // Checking
    bool isSatisfiedBy(vec<int> &tuple) override;
};
}   // namespace Cosoco

#endif   // COSOCO_EXACTLYKVARIABLE_H
