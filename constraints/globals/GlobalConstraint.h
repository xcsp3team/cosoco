#ifndef GLOBALCONSTRAINT_H
#define GLOBALCONSTRAINT_H

#include "constraints/Constraint.h"
namespace Cosoco {

class GlobalConstraint : public Constraint {
   public:
    GlobalConstraint(std::string t, vec<Variable *> &vars) : Constraint(vars) { type = t; }
    GlobalConstraint(std::string t, int sz) : Constraint() { type = std::move(t); }   // Scope initialisation is postponed
};
}   // namespace Cosoco

#endif /* GLOBALCONSTRAINT_H */
