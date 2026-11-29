#include "ElementConstant.h"

#include "solver/Solver.h"

using namespace Cosoco;


//----------------------------------------------
// Check validity
//----------------------------------------------

bool ElementConstant::isSatisfiedBy(vec<int> &tuple) {
    return true;
    int       idx = indexInList == -1 ? tuple[tuple.size() - 1] : tuple[indexInList];
    Variable *x   = getVariableFor(idx);
    for(int i = 0; i < scope.size(); i++)
        if(scope[i] == x)
            return tuple[i] == result;
    return false;
}


//----------------------------------------------
// Filtering
//----------------------------------------------


bool ElementConstant::filter(Variable *dummy) {
    if(indexInList != -1 && solver->decisionLevel() == 0 && indexInList + (startAtOne ? 1 : 0) != result) {
        if(solver->delVal(index, result) == false)
            return false;
    }

    if(index->size() > 1) {   // checking that the values of index are still valid
        for(int idv : index->domain) {
            int v = index->domain.toVal(idv);
            if(getVariableFor(v)->containsValue(result) == false && solver->delVal(index, v) == false)
                return false;
        }
    }

    // Not else : domain can have changed
    if(index->size() == 1) {
        Variable *x = getVariableFor(index->value());   // This value must be equal to result
        if(solver->assignToVal(x, result) == false)
            return false;
        solver->entail(this);
    }
    return true;
}

bool ElementConstant::isResponsibleForConflict(int posx) {
    if((indexInList != -1 && posx == scope.size() - 1) || indexInList == posx)   // the index is responsible
        return true;
    return index->containsValue(posx + (startAtOne ? 1 : 0));
}

//----------------------------------------------
// Constructor and initialisation methods
//----------------------------------------------


ElementConstant::ElementConstant(Problem &p, vec<Variable *> &vars, Variable *i, int kk, bool one)
    : Element(p, "Element Constant", Constraint::createScopeVec(&vars, i), i, one), result(kk) {
    vars.copyTo(list);
    indexInList = vars.firstOccurrenceOf(i);
}
