#include "CosocoCallbacks.h"

#include "DomainSmallValues.h"
#include "constraints/primitives/BasicNodes.h"

// All constraint headers (previously pulled in via FactoryConstraints.cc)
#include <BinaryExtensionSupport.h>
#include <NoGood.h>
#include <STR0.h>
#include "Among.h"
#include "BinPacking.h"
#include "BinPackingLoad.h"
#include "CardinalityF.h"
#include "CardinalityWeak.h"
#include "CompactTable.h"
#include "Constraint.h"
#include "CumulativeVariablesC.h"
#include "CumulativeVariablesH.h"
#include "CumulativeVariablesHW.h"
#include "CumulativeVariablesHWC.h"
#include "CumulativeVariablesW.h"
#include "DisjunctiveVars.h"
#include "Dist2.h"
#include "DoubleDiff.h"
#include "ElementMatrixVariable.h"
#include "MaximumArg.h"
#include "MinimumConstantEQ.h"
#include "Mult.h"
#include "NValuesGEK.h"
#include "Precedence.h"
#include "Reification.h"
#include "SumBoolean.h"
#include "SumLE.h"
#include "Xor.h"
#include "constraints/globals/connection/element/ElementMatrixConstant.h"
#include "constraints/globals/connection/maximum/MaximumVariableEQ.h"
#include "constraints/globals/counting/NValuesEQVar.h"
#include "constraints/globals/graph/Circuit.h"
#include "constraints/globals/packing/Cumulative.h"
#include "constraints/globals/packing/NoOverlap.h"
#include "constraints/globals/summing/SumScalarLEK.h"
#include "constraints/globals/summing/SumScalarLEVar.h"
#include "constraints/primitives/xTimesyEQz.h"
#include "extensions/BinaryExtension.h"
#include "extensions/MDDExtension.h"
#include "extensions/STRNeg.h"
#include "extensions/ShortSTR2.h"
#include "extensions/Unary.h"
#include "genericFiltering/AC3rm.h"
#include "globals/comparison/AllDifferentBC.h"
#include "globals/comparison/DistinctVectors.h"
#include "globals/comparison/Lexicographic.h"
#include "globals/comparison/NotAllEqual.h"
#include "globals/connection/element/ElementConstant.h"
#include "globals/connection/element/ElementVariable.h"
#include "globals/connection/maximum/MaximumConstantGE.h"
#include "globals/connection/maximum/MaximumConstantLE.h"
#include "globals/connection/minimum/MinimumConstantGE.h"
#include "globals/connection/minimum/MinimumConstantLE.h"
#include "globals/connection/minimum/MinimumVariableEQ.h"
#include "globals/counting/AtLeastK.h"
#include "globals/counting/AtMostK.h"
#include "globals/counting/ExactlyK.h"
#include "globals/counting/ExactlyKVariable.h"
#include "globals/counting/NValuesLEK.h"
#include "globals/summing/Sum.h"
#include "globals/summing/SumEQ.h"
#include "globals/summing/SumGE.h"
#include "globals/summing/SumNE.h"
#include "intension/Intension.h"
#include "primitives/Add.h"
#include "primitives/DiffXY.h"
#include "primitives/Disjunctive.h"
#include "primitives/DistXYeqZ.h"
#include "primitives/EQ.h"
#include "primitives/GEUnary.h"
#include "primitives/LE.h"
#include "primitives/LEUnary.h"
#include "primitives/xEqOryk.h"

using namespace Cosoco;

bool CosocoCallbacks::matchParams(const std::vector<XCSP3Core::Node *> &parameters) {
    for(Node *n : parameters) {
        if(n->type == OVAR) {
            auto     *nv = dynamic_cast<NodeVariable *>(n);
            Variable *x  = problem->mapping[nv->var];
            if(x->minimum() != 0 || x->maximum() != 1)
                return false;
            continue;
        }
        if(n->type == ONOT && n->parameters[0]->type == OVAR)
            continue;
        if(n->type == OLE && n->parameters[0]->type == OVAR && n->parameters[1]->type == ODECIMAL)
            continue;
        if(n->type == OLE && n->parameters[0]->type == ODECIMAL && n->parameters[1]->type == OVAR)
            continue;
        if(n->type == OIN && n->parameters[0]->type == OVAR && n->parameters[1]->type == OSET)
            continue;
        if((n->type != OEQ && n->type != ONE) || n->parameters[0]->type != OVAR || n->parameters[1]->type != ODECIMAL)
            return false;
    }
    return true;
}

static bool isSatisfiedBy(XCondition &xc, int v) {
    if(xc.operandType == INTERVAL)
        return (xc.min <= v && v <= xc.max) == (xc.op == IN);
    if(xc.operandType == SET)
        return (std::find(xc.set.begin(), xc.set.end(), v) != xc.set.end()) == (xc.op == IN);
    switch(xc.op) {
        case LE:
            return v <= xc.val;
        case LT:
            return v < xc.val;
        case GE:
            return v >= xc.val;
        case GT:
            return v > xc.val;
        case XCSP3Core::EQ:
            return v == xc.val;
        default:
            return v != xc.val;
    }
}

void CosocoCallbacks::createArrays(std::vector<Node *> &parameters, vec<Variable *> &vars, vec<Cosoco::BasicNode *> &nodes) {
    for(Node *n : parameters) {
        if(n->type == OVAR) {
            auto     *nv2 = dynamic_cast<NodeVariable *>(n);
            Variable *x   = problem->mapping[nv2->var];
            vars.push(x);
            nodes.push(new BasicNodeVar(x));
            continue;
        }
        if(n->type == ONOT) {
            auto     *nv2 = dynamic_cast<NodeVariable *>(n->parameters[0]);
            Variable *x   = problem->mapping[nv2->var];
            vars.push(x);
            nodes.push(new BasicNodeNegVar(x));
            continue;
        }
        if(n->type == OLE && n->parameters[1]->type == OVAR && n->parameters[0]->type == ODECIMAL) {
            auto              *nv2 = dynamic_cast<NodeVariable *>(n->parameters[1]);
            auto              *nc2 = dynamic_cast<NodeConstant *>(n->parameters[0]);
            Variable          *x   = problem->mapping[nv2->var];
            Cosoco::BasicNode *tmp = new BasicNodeGe(x, nc2->val);
            vars.push(x);
            nodes.push(tmp);
            continue;
        }
        if(n->type == OIN && n->parameters[0]->type == OVAR && n->parameters[1]->type == OSET) {
            auto     *nv1 = dynamic_cast<NodeVariable *>(n->parameters[0]);
            auto     *ns2 = dynamic_cast<NodeSet *>(n->parameters[1]);
            Variable *x   = problem->mapping[nv1->var];
            vec<int>  tmp2;
            for(unsigned int i = 0; i < ns2->parameters.size(); i++) {
                NodeConstant *nc = dynamic_cast<NodeConstant *>(ns2->parameters[i]);
                tmp2.push(nc->val);
            }
            Cosoco::BasicNode *tmp = new BasicNodeIn(x, tmp2);
            vars.push(x);
            nodes.push(tmp);
            continue;
        }

        auto              *nv2 = dynamic_cast<NodeVariable *>(n->parameters[0]);
        auto              *nc2 = dynamic_cast<NodeConstant *>(n->parameters[1]);
        Variable          *x   = problem->mapping[nv2->var];
        Cosoco::BasicNode *tmp = nullptr;

        if(n->type == OEQ)
            tmp = new BasicNodeEq(x, nc2->val);
        if(n->type == ONE)
            tmp = new BasicNodeNe(x, nc2->val);
        if(n->type == OLE && n->parameters[0]->type == OVAR)
            tmp = new BasicNodeLe(x, nc2->val);

        vars.push(x);
        nodes.push(tmp);
    }
}

void CosocoCallbacks::beginInstance(InstanceType type) {
    problem                        = type == CSP ? new Problem("") : new OptimizationProblem("");
    optimizationProblem            = type == COP;
    invertOptimization             = false;
    nbMDD                          = 0;
    insideGroup                    = false;
    auxiliaryIdx                   = 0;
    nbIntension2Extention          = 0;
    inArray                        = false;
    recognizeSpecialIntensionCases = false;
}

void CosocoCallbacks::endInstance() {
    problem->delayedConstruction();
    printf("c\nc nb Intensions -> Extensions : %d\nc\n", nbIntension2Extention);
}

void CosocoCallbacks::buildVariableInteger(string id, int minValue, int maxValue) {
    Variable *x =
        problem->createVariable(id, *(new DomainRange(minValue, maxValue)), inArray ? problem->variablesArray.size() - 1 : -1);
    if(inArray == 1) {
        int dim = (int)std::count(id.begin(), id.end(), '[');
        for(int i = 0; i < dim; i++) arrayName.append("[]");
        problem->arrayNames.push_back(arrayName);
    }
    if(inArray) {
        problem->variablesArray.last().push(x);
        inArray = 2;
    }
    mappingXV[id] = new XVariable(id, nullptr);
}

void CosocoCallbacks::buildVariableInteger(string id, vector<int> &values) {
    bool isRange = true;
    for(unsigned int i = 1; i < values.size(); i++)
        if(values[i] != values[i - 1] + 1) {
            isRange = false;
            break;
        }
    if(isRange) {
        buildVariableInteger(id, values[0], values[values.size() - 1]);
        return;
    }

    int       min = values[0];
    int       max = values[values.size() - 1];
    Variable *x   = nullptr;
    /*if(false && max - min <= 10000) {
        std::cout << "ici \n";
        buildVariableInteger(id, min, max);
        Variable *x = problem->variables.last();
        problem->addConstraint(new Unary(*problem, x, vector2vec(values), true));
        x->domain.fakeSize = values.size();
        return;
        x = problem->createVariable(id, *(new DomainSmallValue(vector2vec(values))),
                                    inArray ? problem->variablesArray.size() - 1 : -1);

    }*/
    if(max - min < 1000) {
        buildVariableInteger(id, values[0], values[values.size() - 1]);
        Variable *x = problem->variables.last();
        problem->addConstraint(new Unary(*problem, x, vector2vec(values), true));
        return;
    }

    x = problem->createVariable(id, *(new DomainValue(vector2vec(values))), inArray ? problem->variablesArray.size() - 1 : -1);
    if(inArray == 1) {
        int dim = (int)std::count(id.begin(), id.end(), '[');
        for(int i = 0; i < dim; i++) arrayName += "[]";
        problem->arrayNames.push_back(arrayName);
    }
    if(inArray) {
        problem->variablesArray.last().push(x);
        inArray = 2;
    }
    mappingXV[id] = new XVariable(id, nullptr);
}

void CosocoCallbacks::beginVariableArray(string id) {
    problem->variablesArray.push();
    arrayName = id;
    inArray   = 1;
}

void CosocoCallbacks::endVariableArray() { inArray = 0; }

void CosocoCallbacks::endVariables() {
    nbInitialsVariables     = problem->nbVariables();
    problem->nbOriginalVars = problem->nbVariables();
}

void CosocoCallbacks::initGroups() {
    insideGroup = true;
    nbMDD       = 0;
    nbIntension = -1;
}


void CosocoCallbacks::beginGroup(string name) { initGroups(); }


void CosocoCallbacks::endGroup() { insideGroup = false; }


void CosocoCallbacks::beginSlide(string id, bool circular) { initGroups(); }


void CosocoCallbacks::endSlide() {
    insideGroup = false;
    initGroups();
}


void CosocoCallbacks::beginBlock(string classes) { initGroups(); }


void CosocoCallbacks::endBlock() {
    initGroups();
    insideGroup = false;
}


void CosocoCallbacks::beginObjectives() { startToParseObjective = true; }


//--------------------------------------------------------------------------------------
// Basic constraints
//--------------------------------------------------------------------------------------

void CosocoCallbacks::buildConstraintFalse(string id) {
    std::cout << "c constraint " + id + " is always false (see during parsing)\n";
    problem->isUnsatisfiable = true;
}

void CosocoCallbacks::buildConstraintExtension(string id, vector<XVariable *> list, vector<vector<int>> &origTuples, bool support,
                                               bool hasStar) {
    if(hasStar && !support)
        throw runtime_error("Extension constraint with star and conflict tuples is not yet supported");
    toMyVariables(list);
    buildConstraintExtension2(id, vars, origTuples, support, hasStar);
}

void CosocoCallbacks::buildConstraintExtensionAs(string id, vector<XVariable *> list, bool support, bool hasStar) {
    createExtensionAs(toMyVariables(list), problem->constraints.last());
}

void CosocoCallbacks::buildConstraintExtension2(const string &id, vec<Variable *> &scope, const vector<vector<int>> &origTuples,
                                                bool support, bool hasStar) {
    vec<vec<int>> tuples;
    tuples.growTo(origTuples.size());

    for(unsigned int i = 0; i < origTuples.size(); i++) {
        tuples[i].growTo(scope.size());
        for(int j = 0; j < scope.size(); j++) {
            tuples[i][j] = origTuples[i][j] == STAR ? STAR : scope[j]->domain.toIdv(origTuples[i][j]);
        }
    }
    createExtension(scope, tuples, support, hasStar);
}


void CosocoCallbacks::buildConstraintExtension(string id, XVariable *variable, vector<int> &tuples, bool support, bool hasStar) {
    if(hasStar)
        throw runtime_error("Extension constraint with star is not yet supported");

    problem->addConstraint(new Unary(*problem, problem->mapping[variable->id], vector2vec(tuples), support));
}


void CosocoCallbacks::buildConstraintIntension(string id, Tree *tree) { manageIntension->intension(id, tree); }

void CosocoCallbacks::buildConstraintPrimitive(string id, OrderType op, XVariable *x, int k,
                                               XVariable *y) {   // x + k op y
    assert(op == LE || op == LT || op == EQ || op == NE);


    if(k == 0 && (op == EQ || op == NE)) {
        vars.clear();
        vars.push(problem->mapping[x->id]);
        vars.push(problem->mapping[y->id]);
        if(op == EQ)
            createAllEqual(vars);
        else
            createAllDiff(vars);
        return;
    }
    if(op == LE || op == LT) {
        vars.clear();
        vars.push(problem->mapping[x->id]);
        vars.push(problem->mapping[y->id]);
        if(op == LT)
            problem->addConstraint(new Lt(*problem, vars[0], vars[1], k));
        else
            problem->addConstraint(new Le(*problem, vars[0], vars[1], k));
        return;
    }
    string t = k == 0 ? x->id : "add(" + x->id + "," + std::to_string(k) + ")";
    string tmp;
    if(op == EQ)
        tmp = "eq(";
    if(op == NE)
        tmp = "ne(";
    assert(op == EQ || op == NE);
    tmp = tmp + t + "," + y->id + ")";
    buildConstraintIntension(id, new Tree(tmp));   // TODO
}

void CosocoCallbacks::buildConstraintPrimitive(string id, OrderType op, XVariable *xx,
                                               int k) {   // x op k op is <= or >=
    Variable *x = problem->mapping[xx->id];
    vec<int>  values;
    for(int idv : x->domain) {
        int v = x->domain.toVal(idv);
        if((op == LE && v <= k) || (op == GE && v >= k))
            values.push(v);
    }
    problem->addConstraint(new Unary(*problem, x, values, true));
}

void CosocoCallbacks::buildConstraintPrimitive(string id, XVariable *xx, bool in, int min,
                                               int max) {   // x in/notin [min,max]
    Variable *x = problem->mapping[xx->id];
    vec<int>  values;
    for(int idv : x->domain) {
        int v = x->domain.toVal(idv);
        if(min <= v && v <= max)
            values.push(v);
    }
    problem->addConstraint(new Unary(*problem, x, values, in));
}


void CosocoCallbacks::buildConstraintMult(string id, XVariable *x, XVariable *y, XVariable *z) {
    if(x == y || x == z || y == z) {
        cout << "eq(" + z->id + ",mul(" + x->id + "," + y->id + "))\n";
        buildConstraintIntension(id, new Tree("eq(" + z->id + ",mul(" + x->id + "," + y->id + "))"));
        return;
    }
    Variable *xx = problem->mapping[x->id];
    Variable *yy = problem->mapping[y->id];
    Variable *zz = problem->mapping[z->id];
    createMult(xx, yy, zz);
}

//--------------------------------------------------------------------------------------
// Language  constraints
//--------------------------------------------------------------------------------------

Cosoco::MDD *CosocoCallbacks::sameMDDAsPrevious(vec<Variable *> &list) {
    if(insideGroup && nbMDD) {   // Check is the MDD is the same
        auto *ext = dynamic_cast<MDDExtension *>(problem->constraints.last());
        assert(ext != nullptr);
        assert(list.size() == ext->scope.size());
        int same = true;
        for(int i = 0; i < list.size(); i++)
            if(list[i]->minimum() != ext->scope[i]->minimum() || list[i]->maximum() != ext->scope[i]->maximum() ||
               list[i]->domain.maxSize() != ext->scope[i]->domain.maxSize()) {
                same = false;
                break;
            }
        if(same)
            return ext->mdd;
    }
    return nullptr;
}


void CosocoCallbacks::buildConstraintMDD(string id, vector<XVariable *> &list, vector<XTransition> &transitions) {
    toMyVariables(list, vars);
    Cosoco::MDD *mdd = nullptr;
    if((mdd = sameMDDAsPrevious(vars)) != nullptr)
        problem->addConstraint(new MDDExtension(*problem, vars, mdd));
    else {
        vec<XTransition *> trans;
        for(auto &transition : transitions) trans.push(&transition);
        problem->addConstraint(new MDDExtension(*problem, vars, trans));
    }
    nbMDD++;
}


void CosocoCallbacks::buildConstraintRegular(string id, vector<XVariable *> &list, string start, vector<string> &final,
                                             vector<XTransition> &transitions) {
    toMyVariables(list, vars);

    // Some variables can appear multiple times.... We replace by a new variable and an allequal
    for(Variable *x : vars) x->fake = 0;
    for(int i = 0; i < vars.size(); i++) {
        if(vars[i]->fake == 1) {
            string       auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
            DomainRange *dr     = nullptr;
            if((dr = dynamic_cast<DomainRange *>(&vars[i]->domain)) != nullptr) {
                buildVariableInteger(auxVar, dr->minimum(), dr->maximum());
            } else {
                auto *dv = dynamic_cast<DomainValue *>(&vars[i]->domain);
                assert(dv != nullptr);
                vector<int> values;
                for(int idv : *dv) values.push_back(idv);
                buildVariableInteger(auxVar, values);
            }
            vec<Variable *> tmp;
            tmp.push(vars[i]);
            tmp.push(problem->variables.last());
            createAllEqual(tmp);
            vars[i] = problem->variables.last();
        }
        vars[i]->fake = 1;
    }

    Cosoco::MDD *mdd = nullptr;
    if((mdd = sameMDDAsPrevious(vars)) != nullptr)
        problem->addConstraint(new MDDExtension(*problem, vars, mdd));
    else {
        vec<XTransition *> trans;
        for(auto &transition : transitions) trans.push(&transition);
        problem->addConstraint(new MDDExtension(*problem, vars, MDD::buildFromAutomata(vars, std::move(start), final, trans)));
    }
}

//--------------------------------------------------------------------------------------
// Graph constraints
//--------------------------------------------------------------------------------------

void CosocoCallbacks::buildConstraintCircuit(string id, vector<XVariable *> &list, int startIndex) {
    if(startIndex != 0)
        throw runtime_error("Circuit with startIndex != 0 is not yet supported");

    toMyVariables(list, vars);
    problem->addConstraint(new Circuit(*problem, vars));
}


//--------------------------------------------------------------------------------------
// Comparison constraints
//--------------------------------------------------------------------------------------

void CosocoCallbacks::buildConstraintAlldifferent(string id, vector<XVariable *> &list) {
    createAllDiff(toMyVariables(list));
}


void CosocoCallbacks::buildConstraintAlldifferentExcept(string id, vector<XVariable *> &list, vector<int> &except) {
    createAllDiffExcept(toMyVariables(list), except);
}

void CosocoCallbacks::buildConstraintAlldifferent(string id, vector<Tree *> &trees) {
    vector<string> auxiliaryVariables;
    insideGroup = false;
    createAuxiliaryVariablesAndExpressions(trees, auxiliaryVariables);
    // Create the new objective
    // core duplication is here
    vars.clear();
    for(auto &auxiliaryVariable : auxiliaryVariables) vars.push(problem->mapping[auxiliaryVariable]);
    createAllDiff(vars);
    /*
    for(unsigned int i = 0; i < trees.size(); i++) {
        for(unsigned int j = i + 1; j < trees.size(); j++) {
            auto *n = new NodeNE();
            n->addParameter(trees[i]->root);
            n->addParameter(trees[j]->root);
            Tree *tmp = new Tree(n);
            // Problem with scope
            for(const string &s : trees[i]->listOfVariables) tmp->listOfVariables.push_back(s);
            for(const string &s : trees[j]->listOfVariables)
                if(std::find(tmp->listOfVariables.begin(), tmp->listOfVariables.end(), s) == tmp->listOfVariables.end())
                    tmp->listOfVariables.push_back(s);
            assert(tmp != nullptr);
            buildConstraintIntension(id, tmp);
        }
    }*/
}


void CosocoCallbacks::buildConstraintAlldifferentList(string id, vector<vector<XVariable *>> &origlists) {
    vec<vec<Variable *>> lists;
    for(auto &origlist : origlists) {
        lists.push();
        toMyVariables(origlist, lists.last());
    }
    problem->addConstraint(new DistinctVectorsK(*problem, lists));
}


void CosocoCallbacks::buildConstraintAlldifferentMatrix(string id, vector<vector<XVariable *>> &matrix) {
    // lines
    for(auto &list : matrix) buildConstraintAlldifferent(id, list);

    // columns
    for(unsigned int i = 0; i < matrix[0].size(); i++) {
        vector<XVariable *> alldiff;
        for(unsigned int j = 0; j < matrix.size(); j++) alldiff.push_back(matrix[j][i]);
        buildConstraintAlldifferent(id, alldiff);
    }
}


void CosocoCallbacks::buildConstraintAllEqual(string id, vector<XVariable *> &list) {
    createAllEqual(toMyVariables(list));
}


void CosocoCallbacks::buildConstraintNotAllEqual(string id, vector<XVariable *> &list) {
    problem->addConstraint(new NotAllEqual(*problem, toMyVariables(list)));
}


void CosocoCallbacks::buildConstraintOrdered(string id, vector<XVariable *> &list, OrderType order) {
    vector<int> lengths;
    createOrdered(toMyVariables(list), lengths, order);
}


void CosocoCallbacks::buildConstraintOrdered(string id, vector<XVariable *> &list, vector<int> &lengths, OrderType order) {
    createOrdered(toMyVariables(list), lengths, order);
}

void CosocoCallbacks::buildConstraintOrdered(string id, vector<XVariable *> &list, vector<XVariable *> &lengths,
                                             OrderType order) {
    vec<Variable *> vars, _lengths;
    toMyVariables(list, vars);
    toMyVariables(lengths, _lengths);
    createOrderedVars(vars, _lengths, order);
}

void CosocoCallbacks::buildConstraintLex(string id, vector<vector<XVariable *>> &lists, OrderType order) {
    vec<Variable *> list1, list2;
    for(unsigned int i = 0; i < lists.size() - 1; i++) {
        if(dynamic_cast<XInteger *>(lists[i][0]) != nullptr) {
            list1.clear();
            for(XVariable *xv : lists[i]) {
                auto  *xi     = dynamic_cast<XInteger *>(xv);
                string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
                buildVariableInteger(auxVar, xi->value, xi->value);
                list1.push(problem->mapping[auxVar]);
            }
        } else
            toMyVariables(lists[i], list1);
        if(dynamic_cast<XInteger *>(lists[i + 1][0]) != nullptr) {
            list2.clear();
            for(XVariable *xv : lists[i + 1]) {
                auto  *xi     = dynamic_cast<XInteger *>(xv);
                string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
                buildVariableInteger(auxVar, xi->value, xi->value);
                list2.push(problem->mapping[auxVar]);
            }
        } else
            toMyVariables(lists[i + 1], list2);

        createLex(list1, list2, order);
    }
}


void CosocoCallbacks::buildConstraintLexMatrix(string id, vector<vector<XVariable *>> &matrix, OrderType order) {
    // lines
    buildConstraintLex(id, matrix, order);

    // columns
    vector<vector<XVariable *>> tmatrix;
    for(unsigned int i = 0; i < matrix[0].size(); i++) {
        vector<XVariable *> tmp;
        for(unsigned int j = 0; j < matrix.size(); j++) tmp.push_back(matrix[j][i]);
        tmatrix.push_back(tmp);
    }
    buildConstraintLex(id, tmatrix, order);
}


//--------------------------------------------------------------------------------------
// Summing and counting constraints
//--------------------------------------------------------------------------------------

void CosocoCallbacks::buildConstraintSum(string id, vector<XVariable *> &list, XCondition &xc) {
    bool sumboolean = true;
    if(xc.operandType == INTEGER && (xc.op == EQ || xc.op == LE || xc.op == GE)) {
        toMyVariables(list);
        for(Variable *x : vars)
            if(x->minimum() != 0 || x->maximum() != 1) {
                sumboolean = false;
                break;
            }

        if(sumboolean) {
            if(xc.op == EQ) {
                problem->addConstraint(new SumBooleanEQ(*problem, vars, xc.val));
                return;
            }
            if(xc.op == LE) {
                problem->addConstraint(new SumBooleanLE(*problem, vars, xc.val));
                return;
            }
            if(xc.op == GE) {
                problem->addConstraint(new SumBooleanGE(*problem, vars, xc.val));
                return;
            }
        }
    }

    if(xc.operandType == INTERVAL) {
        toMyVariables(list);
        createSumSimple(vars, xc.min, GE);
        createSumSimple(vars, xc.max, LE);
        return;
    }

    if(xc.operandType == INTEGER && xc.op != NE && xc.op != IN && xc.op != NOTIN) {
        toMyVariables(list);
        createSumSimple(vars, xc.val, xc.op);
        return;
    }

    vector<int> coeffs;
    coeffs.assign(list.size(), 1);
    buildConstraintSum(id, list, coeffs, xc);
}


void CosocoCallbacks::buildConstraintSum(string id, vector<XVariable *> &list, vector<int> &origcoeffs, XCondition &xc) {
    if(list.empty() && xc.operandType != VARIABLE) {   // All the terms cancel out (see normalizeSum): the sum is 0
        if(isSatisfiedBy(xc, 0))
            return;
        buildConstraintFalse(id);
        return;
    }
    vars.clear();
    toMyVariables(list, vars);
    buildConstraintSum(id, vars, origcoeffs, xc);
}


void CosocoCallbacks::buildConstraintSum(string id, vec<Variable *> &variables, vector<int> &coeffs, XCondition &xc) {
    string xcvar        = xc.var;
    bool   varCondition = xc.operandType == VARIABLE;
    vector2vec(coeffs);
    vec<Variable *> tmpVars;
    if(xc.operandType == INTEGER) {
        bool sumboolean = true;
        for(unsigned int i = 0; i < coeffs.size(); i++) {
            if(coeffs[i] != 1 || variables[i]->isBoolean() == false) {
                sumboolean = false;
                break;
            }
        }

        if(sumboolean) {
            if(xc.op == EQ) {
                problem->addConstraint(new SumBooleanEQ(*problem, variables, xc.val));
                return;
            }
            if(xc.op == LE || xc.op == LT) {
                problem->addConstraint(new SumBooleanLE(*problem, variables, xc.op == LE ? xc.val : xc.val - 1));
                return;
            }
            if(xc.op == GE || xc.op == GT) {
                problem->addConstraint(new SumBooleanGE(*problem, variables, xc.op == GE ? xc.val : xc.val + 1));
                return;
            }
        }
    }
    variables.copyTo(tmpVars);
    if(varCondition) {
        xc.operandType = INTEGER;
        xc.val         = 0;
        tmpVars.push(problem->mapping[xcvar]);
        vals.push(-1);
    }
    if(xc.op != IN && xc.op != NOTIN) {
        createSum(tmpVars, vals, xc.val, xc.op);
        return;
    }

    if(xc.op == IN && xc.operandType == INTERVAL) {
        createSum(tmpVars, vals, xc.min, GE);
        createSum(tmpVars, vals, xc.max, LE);
        return;
    }

    if(xc.op == IN) {
        string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
        buildVariableInteger(auxVar, xc.set);
        vector2vec(coeffs);   // Be careful we change the vector vals :(
        vals.push(-1);
        tmpVars.push(problem->mapping[auxVar]);
        createSum(tmpVars, vals, 0, EQ);
        return;
    }
    std::vector<int> tmp;
    if(xc.operandType == INTERVAL) {
        for(int i = xc.min; i <= xc.max; i++) tmp.push_back(i);
    } else
        tmp.assign(xc.set.begin(), xc.set.end());

    for(int i : tmp) createSum(tmpVars, vals, i, NE);
}


void CosocoCallbacks::buildConstraintSum(string id, vector<XVariable *> &list, vector<XVariable *> &coeffs, XCondition &xc) {
    bool scalar = true;
    for(unsigned int i = 0; i < list.size(); i++) {
        if(list[i]->domain->minimum() != 0 || list[i]->domain->maximum() != 1) {
            scalar = false;
            break;
        }
        if(coeffs[i]->domain->minimum() != 0 || coeffs[i]->domain->maximum() != 1) {
            scalar = false;
            break;
        }
    }
    if(scalar && xc.operandType == INTEGER && xc.op == LE) {
        vars.clear();
        vec<Variable *> c;
        toMyVariables(list, vars);
        toMyVariables(coeffs, c);
        createSumScalarLE(vars, c, xc.val);
        return;
    }

    if(scalar && xc.operandType == VARIABLE && xc.op == LE) {
        vars.clear();
        vec<Variable *> c;
        toMyVariables(list, vars);
        toMyVariables(coeffs, c);
        Variable *z = problem->mapping[xc.var];
        createSumScalarLEVar(vars, c, z);
        return;
    }
    vector<Tree *> trees;

    for(unsigned int i = 0; i < list.size(); i++) trees.push_back(new Tree("mul(" + list[i]->id + "," + coeffs[i]->id + ")"));

    buildConstraintSum(id, trees, xc);
}


void CosocoCallbacks::buildConstraintSum(string id, vector<Tree *> &trees, XCondition &cond) {
    if(cond.operandType == INTEGER) {
        vector<Node *> parameters;
        parameters.reserve(trees.size());
        for(Tree *t : trees) parameters.push_back(t->root);
        if((cond.op == LE || cond.op == GE || cond.op == LT || cond.op == GT || cond.op == EQ) && matchParams(parameters)) {
            vec<Cosoco::BasicNode *> nodes;
            vec<Variable *>          vars;
            createArrays(parameters, vars, nodes);
            switch(cond.op) {
                case LE: problem->addConstraint(new SumBooleanGenLE(*problem, nodes, vars, cond.val)); break;
                case LT: problem->addConstraint(new SumBooleanGenLE(*problem, nodes, vars, cond.val - 1)); break;
                case GE: problem->addConstraint(new SumBooleanGenGE(*problem, nodes, vars, cond.val)); break;
                case GT: problem->addConstraint(new SumBooleanGenGE(*problem, nodes, vars, cond.val + 1)); break;
                case EQ: problem->addConstraint(new SumBooleanGenEQ(*problem, nodes, vars, cond.val)); break;
                default: throw runtime_error("Operator not expected in SumBooleanGen");
            }
            return;
        }
    }
    vector<int> coeffs;
    coeffs.assign(trees.size(), 1);
    buildConstraintSum(id, trees, coeffs, cond);
}


void CosocoCallbacks::buildConstraintSum(string id, vector<Tree *> &trees, vector<int> &coefs, XCondition &cond) {
    vector<string> auxiliaryVariables;
    insideGroup = false;
    createAuxiliaryVariablesAndExpressions(trees, auxiliaryVariables);
    // Create the new objective
    // core duplication is here
    vars.clear();
    for(auto &auxiliaryVariable : auxiliaryVariables) vars.push(problem->mapping[auxiliaryVariable]);
    buildConstraintSum(id, vars, coefs, cond);
}


void CosocoCallbacks::buildConstraintAtMost(string id, vector<XVariable *> &list, int value, int k) {
    problem->addConstraint(new AtMostK(*problem, toMyVariables(list), k, value));
}


void CosocoCallbacks::buildConstraintAtLeast(string id, vector<XVariable *> &list, int value, int k) {
    problem->addConstraint(new AtLeastK(*problem, toMyVariables(list), k, value));
}


void CosocoCallbacks::buildConstraintExactlyK(string id, vector<XVariable *> &list, int value, int k) {
    problem->addConstraint(new ExactlyK(*problem, toMyVariables(list), k, value));
}


void CosocoCallbacks::buildConstraintExactlyVariable(string id, vector<XVariable *> &list, int value, XVariable *x) {
    problem->addConstraint(new ExactlyKVariable(*problem, toMyVariables(list), problem->mapping[x->id], value));
    // Note: ExactlyKVariable(Problem&, vars, Variable* k, int val) — k is the variable, val is the value
}


void CosocoCallbacks::buildConstraintNValues(string id, vector<XVariable *> &list, XCondition &xc) {
    if(xc.operandType == VARIABLE && xc.op == EQ) {
        problem->addConstraint(new NValuesEQVar(*problem, toMyVariables(list), problem->mapping[xc.var]));
        return;
    }
    if(xc.operandType == VARIABLE)
        throw runtime_error("c Such nValues constraint Not yes supported");

    if(xc.operandType == INTEGER) {
        if(xc.op == LE) {
            problem->addConstraint(new NValuesLEK(*problem, toMyVariables(list), xc.val));
            return;
        }
        if(xc.op == LT) {
            problem->addConstraint(new NValuesLEK(*problem, toMyVariables(list), xc.val - 1));
            return;
        }
        if(xc.op == GE) {
            problem->addConstraint(new NValuesGEK(*problem, toMyVariables(list), xc.val));
            return;
        }
        if(xc.op == GT) {
            problem->addConstraint(new NValuesGEK(*problem, toMyVariables(list), xc.val + 1));
            return;
        }
        if(xc.op == EQ) {
            string           auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
            std::vector<int> tmp;
            tmp.push_back(xc.val);
            buildVariableInteger(auxVar, tmp);
            problem->addConstraint(new NValuesEQVar(*problem, toMyVariables(list), problem->mapping[auxVar]));
            return;
        }
        throw runtime_error("c Such nValues constraint Not yes supported");
    }
    if(xc.op == IN) {
        string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
        if(xc.operandType == INTERVAL)
            buildVariableInteger(auxVar, xc.min, xc.max);
        else
            buildVariableInteger(auxVar, xc.set);
        problem->addConstraint(new NValuesEQVar(*problem, toMyVariables(list), problem->mapping[auxVar]));
        return;
    }
    assert(xc.op == NOTIN);
    int              min  = INT_MAX;
    int              max  = INT_MIN;
    vec<Variable *> &vars = toMyVariables(list);
    for(Variable *x : vars) {
        if(x->minimum() < min)
            min = x->minimum();
        if(x->maximum() > max)
            max = x->maximum();
    }
    string     auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
    XVariable *aux    = new XVariable(auxVar, nullptr);
    buildVariableInteger(auxVar, 1, max - min + 2);
    problem->addConstraint(new NValuesEQVar(*problem, toMyVariables(list), problem->mapping[auxVar]));
    if(xc.operandType == SET)
        buildConstraintExtension(id, aux, xc.set, false, false);
    else {
        std::vector<int> tmp;
        for(int i = xc.min; i <= xc.max; i++) tmp.push_back(i);
        buildConstraintExtension(id, aux, tmp, false, false);
    }
}

void CosocoCallbacks::buildConstraintNValues(string id, vector<Tree *> &trees, XCondition &xc) {
    vector<string> auxiliaryVariables;
    insideGroup = false;
    createAuxiliaryVariablesAndExpressions(trees, auxiliaryVariables);
    vector<XVariable *> tmp;
    for(auto &auxiliaryVariable : auxiliaryVariables) {
        tmp.push_back(new XVariable(auxiliaryVariable, nullptr));
    }
    buildConstraintNValues(id, tmp, xc);
}

void CosocoCallbacks::buildConstraintCount(string id, vector<XVariable *> &list, vector<XVariable *> &values, XCondition &xc) {
    if(values.size() == 1) {
        vector<Tree *> trees;
        for(auto &xv : list) {
            string s = "eq(" + xv->id + "," + values[0]->id + ")";
            trees.push_back(new Tree(s));
        }
        buildConstraintSum(id, trees, xc);
        return;
    }
    throw runtime_error("c some count with variables values constraint is not yet supported ");
}


void CosocoCallbacks::buildConstraintCount(string id, vector<Tree *> &trees, vector<int> &values, XCondition &xc) {
    if(values.size() == 1) {
        bool allLogical = true;
        for(auto *tree : trees)
            if(isPredicateOperator(tree->root->type) == false)
                allLogical = false;
        if(allLogical && values[0] == 1)
            return buildConstraintSum(id, trees, xc);
        vector<Tree *> newtrees;

        for(auto &tree : trees) {
            string s = "eq(" + tree->toString() + "," + to_string(values[0]) + ")";
            newtrees.push_back(new Tree(s));
        }
        buildConstraintSum(id, newtrees, xc);
        return;
    }
    throw runtime_error("c some count with trees and multiple values constraint is not yet supported ");
}

std::string joinVector(std::vector<int> &array) {
    std::ostringstream oss;
    for(size_t i = 0; i < array.size(); ++i) {
        oss << array[i];
        if(i != array.size() - 1) {
            oss << ",";
        }
    }
    return oss.str();
}

void CosocoCallbacks::buildConstraintCount(string id, vector<Tree *> &trees, vector<XVariable *> &values, XCondition &xc) {
    // TODO WARNING
    if(values.size() == 1) {
        vector<Tree *> newtrees;
        for(auto &tree : trees) {
            string s = "eq(" + tree->toString() + "," + values[0]->id + ")";
            newtrees.push_back(new Tree(s));
        }
        buildConstraintSum(id, newtrees, xc);
        return;
    }
    throw runtime_error("c some count with trees and multiple values variables constraint is not yet supported ");
}

void CosocoCallbacks::buildConstraintCount(string id, vector<XVariable *> &list, vector<int> &values, XCondition &xc) {
    vector<Tree *> trees;
    if(values.size() == 1) {
        for(auto &xv : list) {
            string s = "eq(" + xv->id + "," + std::to_string(values[0]) + ")";
            trees.push_back(new Tree(s));
        }
        buildConstraintSum(id, trees, xc);
        return;
    }
    std::string tmp = joinVector(values);
    for(auto &xv : list) {
        string s = "in(" + xv->id + ",set(" + tmp + "))";
        std::cout << s << std::endl;
        trees.push_back(new Tree(s));
    }
    buildConstraintSum(id, trees, xc);
    return;
}


void CosocoCallbacks::buildConstraintAmong(string id, vector<XVariable *> &list, vector<int> &values, int k) {
    problem->addConstraint(new Among(*problem, toMyVariables(list), vector2vec(values), k));
}


void CosocoCallbacks::buildConstraintCardinality(string id, vector<XVariable *> &list, vector<int> values, vector<int> &intOccurs,
                                                 bool closed) {
    /*vec<Variable *> occurs;
    for(int value : intOccurs) {
        string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
        buildVariableInteger(auxVar, value, value);
        auto *x = new XVariable(auxVar, nullptr);
        occurs.push(problem->mapping[x->id]);
    }
    createCardinality(toMyVariables(list), vector2vec(values), occurs);
    */
    vec<int> v;
    vector2vec(values);
    vals.copyTo(v);
    vec<int> min;
    vector2vec(intOccurs);
    vals.copyTo(min);
    problem->addConstraint(new CardinalityM(*problem, toMyVariables(list), v, min, min));
}


void CosocoCallbacks::buildConstraintCardinality(string id, vector<XVariable *> &list, vector<int> values,
                                                 vector<XVariable *> &varOccurs, bool closed) {
    vec<Variable *> occurs;
    for(auto &xv : varOccurs) {
        occurs.push(problem->mapping[xv->id]);
    }
    problem->addConstraint(new CardinalityF(*problem, toMyVariables(list), vector2vec(values), occurs));
}


void CosocoCallbacks::buildConstraintCardinality(string id, vector<XVariable *> &list, vector<int> values,
                                                 vector<XInterval> &intervalOccurs, bool closed) {
    /*vec<Variable *> occurs;
    for(XInterval &xi : intervalOccurs) {
        string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
        buildVariableInteger(auxVar, xi.min, xi.max);
        auto *x = new XVariable(auxVar, nullptr);
        occurs.push(problem->mapping[x->id]);
    }
    createCardinality(toMyVariables(list), vector2vec(values), occurs);
*/
    vec<int> min, max;
    for(XInterval &xi : intervalOccurs) {
        min.push(xi.min);
        max.push(xi.max);
    }
    problem->addConstraint(new CardinalityM(*problem, toMyVariables(list), vector2vec(values), min, max));
}


//--------------------------------------------------------------------------------------
// Connection constraints
//--------------------------------------------------------------------------------------

string CosocoCallbacks::createExpression(string minmax, OrderType op, vector<XVariable *> &list, string value) {
    string o;

    if(op == LE)
        o = "le";
    if(op == LT)
        o = "lt";
    if(op == GE)
        o = "ge";
    if(op == GT)
        o = "gt";
    if(op == EQ)
        o = "eq";
    if(op == NE)
        o = "ne";
    if(op == IN)
        throw runtime_error("not yet supported");

    string tmp = o + "(" + value + "," + minmax + "(";
    for(unsigned int i = 0; i < list.size(); i++) tmp += (i != 0 ? "," : "") + list[i]->id;
    tmp = tmp + "))";
    return tmp;
}


void CosocoCallbacks::buildConstraintMaximum(string id, vector<Tree *> &list, XCondition &xc) {
    if(xc.operandType == VARIABLE) {
        if(xc.op == EQ) {
            vector<string> auxiliaryVariables;
            insideGroup = false;
            createAuxiliaryVariablesAndExpressions(list, auxiliaryVariables);
            vars.clear();
            for(auto &auxiliaryVariable : auxiliaryVariables) vars.push(problem->mapping[auxiliaryVariable]);
            createMaximumVariableEQ(vars, problem->mapping[xc.var]);
            return;
        }
    }
    throw runtime_error("Maximum over set is not yet supported");
}

void CosocoCallbacks::buildConstraintMinimum(string id, vector<Tree *> &list, XCondition &xc) {
    if(xc.operandType == VARIABLE) {
        if(xc.op == EQ) {
            vector<string> auxiliaryVariables;
            insideGroup = false;
            createAuxiliaryVariablesAndExpressions(list, auxiliaryVariables);
            vars.clear();
            for(auto &auxiliaryVariable : auxiliaryVariables) vars.push(problem->mapping[auxiliaryVariable]);
            createMinimumVariableEQ(vars, problem->mapping[xc.var]);
            return;
        }
    }
    throw runtime_error("minimum over set is not yet supported");
}

void CosocoCallbacks::buildConstraintMaximumArg(string id, vector<XVariable *> &list, RankType rank, XCondition &xc) {
    if(xc.op != EQ || xc.operandType != VARIABLE)
        throw runtime_error("maximum arg with condition != (eq,x) not yet implemented");
    problem->addConstraint(new MaximumArg(*problem, toMyVariables(list), problem->mapping[xc.var], rank));
}


void CosocoCallbacks::buildConstraintMaximumArg(string id, vector<Tree *> &list, RankType rank, XCondition &xc) {
    vector<string> auxiliaryVariables;
    insideGroup = false;
    createAuxiliaryVariablesAndExpressions(list, auxiliaryVariables);
    vector<XVariable *> xvars;
    for(auto &auxiliaryVariable : auxiliaryVariables) xvars.push_back(new XVariable(auxiliaryVariable, nullptr));   // ugly
    buildConstraintMaximumArg(id, xvars, rank, xc);
}

void CosocoCallbacks::buildConstraintMaximum(string id, vector<XVariable *> &list, XCondition &xc) {
    if(xc.operandType == VARIABLE) {
        if(xc.op == EQ) {
            toMyVariables(list, vars);
            createMaximumVariableEQ(vars, problem->mapping[xc.var]);
        } else
            buildConstraintIntension(id, new Tree(createExpression("max", xc.op, list, xc.var)));
        return;
    }

    if(xc.operandType == INTEGER) {
        toMyVariables(list, vars);
        if(xc.op == LE || xc.op == LT) {
            problem->addConstraint(new MaximumConstantLE(*problem, vars, xc.op == LE ? xc.val : xc.val - 1));
            return;
        }
        if(xc.op == GE || xc.op == GT) {
            problem->addConstraint(new MaximumConstantGE(*problem, vars, xc.op == GE ? xc.val : xc.val + 1));
            return;
        }

        string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
        buildVariableInteger(auxVar, xc.val, xc.val);
        createMaximumVariableEQ(vars, problem->mapping[auxVar]);
        return;
    }
    // Interval
    toMyVariables(list, vars);
    problem->addConstraint(new MaximumConstantLE(*problem, vars, xc.min));
    problem->addConstraint(new MaximumConstantGE(*problem, vars, xc.max));
}


void CosocoCallbacks::buildConstraintMinimum(string id, vector<XVariable *> &list, XCondition &xc) {
    if(xc.operandType == VARIABLE) {
        if(xc.op == EQ) {
            toMyVariables(list, vars);
            createMinimumVariableEQ(vars, problem->mapping[xc.var]);
        } else
            buildConstraintIntension(id, new XCSP3Core::Tree(createExpression("min", xc.op, list, xc.var)));
        return;
    }

    if(xc.operandType == INTEGER) {
        toMyVariables(list, vars);
        if(xc.op == LE || xc.op == LT) {
            problem->addConstraint(new MinimumConstantLE(*problem, vars, xc.op == LE ? xc.val : xc.val - 1));
            return;
        }
        if(xc.op == GE || xc.op == GT) {
            problem->addConstraint(new MinimumConstantGE(*problem, vars, xc.op == GE ? xc.val : xc.val + 1));
            return;
        }
        problem->addConstraint(new MinimumConstantEQ(*problem, vars, xc.val));
        // string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
        // buildVariableInteger(auxVar, xc.val, xc.val);
        // createMinimumVariableEQ(vars, problem->mapping[auxVar]);
        //  Tree *tmp = new Tree(createExpression("min", xc.op, list, std::to_string(xc.val)));
        //  tmp->prefixe();
        //  buildConstraintIntension(id, new XCSP3Core::Tree(createExpression("min", xc.op, list, std::to_string(xc.val))));
        return;
    }
    /// Interval
    toMyVariables(list, vars);
    problem->addConstraint(new MinimumConstantLE(*problem, vars, xc.min));
    problem->addConstraint(new MinimumConstantGE(*problem, vars, xc.max));
}


void CosocoCallbacks::buildConstraintElement(string id, vector<XVariable *> &list, int startIndex, XVariable *index,
                                             RankType rank, int value) {
    Variable *idx = problem->mapping[index->id];
    problem->addConstraint(new ElementConstant(*problem, toMyVariables(list), idx, value, startIndex == 1));
}


void CosocoCallbacks::buildConstraintElement(string id, vector<XVariable *> &list, int startIndex, XVariable *index,
                                             RankType rank, XVariable *value) {
    if(value->id == index->id) {
        for(XVariable *x : list)
            if(x == value)
                throw runtime_error("Element variable value in list not yet implemented");


        vec<vec<int>> tuples;
        toMyVariables(list);
        vars.push(problem->mapping[value->id]);
        for(int i = 0; i < vars.size(); i++) {
            if(vars[i]->containsValue(i)) {
                tuples.push();
                for(int j = 0; j < vars.size(); j++) tuples.last().push(STAR);
                tuples.last()[i]     = vars[i]->domain.toIdv(i);
                tuples.last().last() = vars.last()->domain.toIdv(i);
            }
        }
        createExtension(vars, tuples, true, true);
        return;
    }

    Variable *idx = problem->mapping[index->id];
    Variable *val = problem->mapping[value->id];
    assert(val != nullptr);
    problem->addConstraint(new ElementVariable(*problem, toMyVariables(list), idx, val, startIndex == 1));
}


void CosocoCallbacks::buildConstraintElement(string id, vector<int> &list, int startIndex, XVariable *index, RankType rank,
                                             XVariable *value) {
    vec<Variable *> tmp;
    vec<vec<int>>   tuples;
    Variable       *idx = problem->mapping[index->id];
    Variable       *val = problem->mapping[value->id];
    tmp.push(idx);
    tmp.push(val);
    for(int idv1 : idx->domain) {
        int v = idx->domain.toVal(idv1) - startIndex;
        if(v >= 0 && v < ((int)list.size()) && val->containsValue(list[v])) {
            tuples.push();
            tuples.last().push(idx->domain.toIdv(v + startIndex));
            tuples.last().push(val->domain.toIdv(list[v]));
        }
    }
    createExtension(tmp, tuples, true, false);
}

void CosocoCallbacks::buildConstraintElement(string id, vector<int> &list, XVariable *index, int startIndex, XCondition &xc) {
    if(xc.operandType == VARIABLE) {
        Variable     *x = problem->mapping[index->id];
        Variable     *z = problem->mapping[xc.var];
        vec<vec<int>> tuples;

        for(int idv : x->domain) {
            int va = x->domain.toVal(idv) - startIndex;
            if(0 <= va && static_cast<unsigned int>(va) < list.size()) {   // if valid value index a in dx
                int v = list[va];
                if(xc.op == EQ) {
                    if(z->containsValue(v)) {
                        tuples.push();
                        tuples.last().push(va + startIndex);
                        tuples.last().push(v);
                    }
                } else {
                    for(int b : z->domain) {
                        int  vb    = z->domain.toVal(b);
                        bool valid = xc.op == LT   ? v < vb
                                     : xc.op == LE ? v <= vb
                                     : xc.op == GE ? v >= vb
                                     : xc.op == GT ? v > vb
                                                   : v != vb;
                        if(valid) {
                            tuples.push();
                            tuples.last().push(va + startIndex);
                            tuples.last().push(vb);
                        }
                    }
                }
            }
        }
        vec<Variable *> tmp;
        tmp.push(x);
        tmp.push(z);
        createExtension(tmp, tuples, true, false);
        return;
    }

    vector<XVariable *> aux;
    for(int value : list) {
        string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
        buildVariableInteger(auxVar, value, value);
        auto *x = new XVariable(auxVar, nullptr);
        aux.push_back(x);
    }
    buildConstraintElement(id, aux, index, startIndex, xc);
}

void CosocoCallbacks::buildConstraintElement(string id, vector<vector<int>> &matrix, int startRowIndex, XVariable *rowIndex,
                                             int startColIndex, XVariable *colIndex, XCondition &xc) {
    if(xc.operandType == INTEGER) {
        vec<Variable *> tmp;
        Variable       *x = problem->mapping[rowIndex->id];
        Variable       *y = problem->mapping[colIndex->id];
        vec<vec<int>>   tuples;

        tmp.push(x);
        tmp.push(y);
        for(int idvx : x->domain) {
            int vx = x->domain.toVal(idvx) + startRowIndex;
            for(int idvy : y->domain) {
                int  vy   = y->domain.toVal(idvy) + startColIndex;
                bool todo = false;
                if(xc.op == EQ && matrix[vx][vy] == xc.val)
                    todo = true;
                if(xc.op == LE && matrix[vx][vy] <= xc.val)
                    todo = true;
                if(xc.op == LT && matrix[vx][vy] < xc.val)
                    todo = true;
                if(xc.op == GE && matrix[vx][vy] >= xc.val)
                    todo = true;
                if(xc.op == GT && matrix[vx][vy] > xc.val)
                    todo = true;
                if(xc.op == NE && matrix[vx][vy] != xc.val)
                    todo = true;
                if(todo) {
                    tuples.push();
                    tuples.last().push(vx - startRowIndex);
                    tuples.last().push(vy - startColIndex);
                }
            }
        }
        createExtension(tmp, tuples, true, false);
        return;
    }

    throw runtime_error("c element with matrix constraint is not yet supported ");
}


void CosocoCallbacks::buildConstraintElement(string id, vector<XVariable *> &list, XVariable *index, int startIndex,
                                             XCondition &xc) {
    if(xc.op == IN) {
        string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
        if(xc.operandType == SET) {
            std::vector<int> tmp(xc.set.begin(), xc.set.end());
            buildVariableInteger(auxVar, tmp);
        } else
            buildVariableInteger(auxVar, xc.min, xc.max);

        xc.op          = EQ;
        xc.operandType = VARIABLE;
        xc.var         = auxVar;
    }
    if(xc.op == EQ) {
        if(xc.operandType == INTEGER) {
            buildConstraintElement(id, list, startIndex, index, ANY, xc.val);
            return;
        } else {
            if(xc.operandType == VARIABLE) {
                auto *x = new XVariable(xc.var, nullptr);
                buildConstraintElement(id, list, startIndex, index, ANY, x);
                return;
            } else {
                throw runtime_error("element with condition interval not yet implemented");
            }
        }

        return;
    }
    insideGroup = false;
    string exp;

    Variable *v   = problem->mapping[list[0]->id];
    int       min = v->minimum();
    int       max = v->maximum();
    for(unsigned int i = 1; i < list.size(); i++) {
        v   = problem->mapping[list[i]->id];
        min = min > v->minimum() ? v->minimum() : min;
        max = max < v->maximum() ? v->maximum() : max;
    }
    string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
    buildVariableInteger(auxVar, min, max);
    string tmp = "";
    if(xc.op == IN || xc.op == NOTIN) {
        tmp = xc.op == IN ? "in(" : "notin(";
        tmp += auxVar + ",";
        bool first = true;
        if(xc.operandType == SET) {
            tmp += "set(";
            for(auto value : xc.set) {
                if(first == false)
                    tmp += ",";
                tmp += std::to_string(value);
                first = false;
            }
            tmp += ")";
        } else {
            assert(xc.operandType == INTERVAL);
            bool first = true;
            tmp += "set(";
            for(int value = xc.min; value <= xc.max; value++) {
                if(first == false)
                    tmp += ",";
                tmp += std::to_string(value);
                first = false;
            }
            tmp += ")";
        }
        tmp += ")";
    } else {
        if(xc.op == LE)
            tmp = "le(";
        if(xc.op == LT)
            tmp = "lt(";
        if(xc.op == GE)
            tmp = "ge(";
        if(xc.op == GT)
            tmp = "gt(";
        if(xc.op == NE)
            tmp = "ne(";
        tmp = tmp + auxVar + "," + (xc.operandType == VARIABLE ? xc.var : std::to_string(xc.val)) + ")";
    }
    std::cout << tmp << std::endl;
    auto *x = new XVariable(auxVar, nullptr);
    buildConstraintIntension(id, new Tree(tmp));
    buildConstraintElement(id, list, startIndex, index, ANY, x);
}

void CosocoCallbacks::buildConstraintElement(string id, vector<vector<int>> &matrix, int startRowIndex, XVariable *rowIndex,
                                             int startColIndex, XVariable *colIndex, XVariable *value) {
    if(startRowIndex != 0 || startColIndex != 0)
        throw runtime_error("Element int matrix with startRowIndex or StartColIndex !=0 not yet supported");

    vec<vec<int>>   tuples;
    vec<Variable *> vars;
    Variable       *row = problem->mapping[rowIndex->id];
    Variable       *col = problem->mapping[colIndex->id];
    Variable       *val = problem->mapping[value->id];
    vars.push(row);
    vars.push(col);
    vars.push(val);

    for(int idr : row->domain) {
        int vr = row->domain.toVal(idr);

        for(int idc : col->domain) {
            int vc = col->domain.toVal(idc);
            if(vr >= 0 && vr < ((int)matrix.size()) && vc >= 0 && vc < ((int)matrix[vr].size()) &&
               val->containsValue(matrix[vr][vc])) {
                tuples.push();
                tuples.last().push(idr);
                tuples.last().push(idc);
                tuples.last().push(val->domain.toIdv(matrix[vr][vc]));
            }
        }
    }
    createExtension(vars, tuples, true, false);
}

void CosocoCallbacks::buildConstraintElement(string id, vector<int> &list, int startIndex, XVariable *index, RankType rank,
                                             int value) {
    Variable *x = problem->mapping[index->id];
    vec<int>  values;
    for(int idv : x->domain) {
        int tmp = x->domain.toVal(idv) + startIndex;
        if(tmp >= 0 && static_cast<unsigned int>(tmp) < list.size() && list[tmp] == value)
            values.push(idv);
    }

    problem->addConstraint(new Unary(*problem, x, values, true));
}


void CosocoCallbacks::buildConstraintElement(string id, vector<vector<XVariable *>> &matrix, int startRowIndex,
                                             XVariable *rowIndex, int startColIndex, XVariable *colIndex, int value) {
    if(rowIndex == colIndex) {
        if(matrix.size() != matrix[0].size())
            throw runtime_error("Problem in element matrix");
        vector<XVariable *> tmp;
        for(unsigned int i = 0; i < matrix.size(); i++) tmp.push_back(matrix[i][i]);

        return buildConstraintElement(id, tmp, startRowIndex, rowIndex, ANY, value);
    }

    vec<vec<Variable *>> m2;


    for(unsigned int i = 0; i < matrix.size(); i++) {
        m2.push();
        for(unsigned int j = 0; j < matrix[i].size(); j++) {
            m2.last().push(problem->mapping[matrix[i][j]->id]);
        }
    }
    problem->addConstraint(new ElementMatrixConstant(*problem, m2, problem->mapping[rowIndex->id], problem->mapping[colIndex->id],
                                                      value));
}

void CosocoCallbacks::buildConstraintElement(string id, vector<vector<XVariable *>> &matrix, int startRowIndex,
                                             XVariable *rowIndex, int startColIndex, XVariable *colIndex, XVariable *value) {
    vec<vec<Variable *>> m2;
    for(unsigned int i = 0; i < matrix.size(); i++) {
        m2.push();
        for(unsigned int j = 0; j < matrix[i].size(); j++) {
            m2.last().push(problem->mapping[matrix[i][j]->id]);
        }
    }

    problem->addConstraint(new ElementMatrixVariable(*problem, m2, problem->mapping[rowIndex->id], problem->mapping[colIndex->id],
                                                      problem->mapping[value->id]));
}

void CosocoCallbacks::buildConstraintChannel(string id, vector<XVariable *> &list, int startIndex) {
    if(startIndex != 0)
        throw runtime_error("Channel is not implemented with index != 0");
    toMyVariables(list);
    createChannel(vars, 0);
    // buildConstraintAlldifferent(id, list);
    for(int i = 0; i < vars.size(); i++) {
        if(vars[i]->minimum() < 0) {
            string tmp = "ge(" + vars[i]->_name + ",0)";
            buildConstraintIntension(id, new XCSP3Core::Tree(tmp));
        }
        if(vars[i]->maximum() >= list.size()) {
            string tmp = "lt(" + vars[i]->_name + "," + std::to_string(list.size()) + ")";
            buildConstraintIntension(id, new XCSP3Core::Tree(tmp));
        }
    }
}

void CosocoCallbacks::buildConstraintChannel(string id, vector<XVariable *> &list1, int startIndex1, vector<XVariable *> &list2,
                                             int startIndex2) {
    vec<Variable *> X;
    vec<Variable *> Y;
    toMyVariables(list1, X);
    toMyVariables(list2, Y);
    createChannelXY(X, Y, startIndex1, startIndex2);
    if(list1.size() == list2.size()) {
        buildConstraintAlldifferent(id, list1);
        buildConstraintAlldifferent(id, list2);
    }
}


void CosocoCallbacks::buildConstraintChannel(string id, vector<XVariable *> &list, int startIndex, XVariable *value) {
    //  return forall(range(list.length), i -> intension(iff(list[i], eq(value, i))));
    int i = 0;
    for(XVariable *x : list) {
        string tmp = "iff(" + x->id + "," + "eq(" + value->id + "," + std::to_string(i + startIndex) + "))";
        i++;
        buildConstraintIntension(id, new XCSP3Core::Tree(tmp));
    }
    if(value->domain->minimum() < 0) {
        string tmp = "ge(" + value->id + ",0)";
        buildConstraintIntension(id, new XCSP3Core::Tree(tmp));
    }
    if(value->domain->maximum() >= list.size()) {
        string tmp = "lt(" + value->id + "," + std::to_string(list.size()) + ")";
        buildConstraintIntension(id, new XCSP3Core::Tree(tmp));
    }
}


//--------------------------------------------------------------------------------------
// packing and schedulling constraints
//--------------------------------------------------------------------------------------


void CosocoCallbacks::buildConstraintNoOverlap(string id, vector<XVariable *> &origins, vector<int> &lengths, bool zeroIgnored) {
    if(!zeroIgnored)
        throw runtime_error("Nooverlap with zeroIgnored not yet supported");
    toMyVariables(origins);
    for(int i = 0; i < vars.size(); i++)
        for(int j = i + 1; j < vars.size(); j++) {
            if(vars[i]->maximum() + lengths[i] <= vars[j]->minimum() || vars[j]->maximum() + lengths[j] <= vars[i]->minimum())
                continue;
            int li = lengths[i], lj = lengths[j];

            string key = vars[i]->idx < vars[j]->idx ? (std::to_string(vars[i]->idx) + "_" + std::to_string(vars[j]->idx) + "_" +
                                                        std::to_string(li) + "_" + std::to_string(lj))
                                                     : (std::to_string(vars[j]->idx) + "_" + std::to_string(vars[i]->idx) + "_" +
                                                        std::to_string(lj) + "_" + std::to_string(li));
            if(allDisjunctives.find(key) != allDisjunctives.end())
                continue;
            allDisjunctives.insert(key);


            string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
            buildVariableInteger(auxVar, 0, 3);
            Variable *aux = problem->mapping[auxVar];

            problem->addConstraint(new Disjunctive(*problem, vars[i], vars[j], lengths[i], lengths[j], aux));
        }
}

void CosocoCallbacks::buildConstraintNoOverlap(string id, vector<XVariable *> &origins, vector<XVariable *> &lengths,
                                               bool zeroIgnored) {
    if(!zeroIgnored)
        throw runtime_error("K dim Nooverlap with zeroIgnored not yet supported");
    for(unsigned int i = 0; i < origins.size(); i++)
        for(unsigned int j = i + 1; j < origins.size(); j++) {
            Variable *xi = problem->mapping[origins[i]->id];
            Variable *xj = problem->mapping[origins[j]->id];
            Variable *wi = problem->mapping[lengths[i]->id];
            Variable *wj = problem->mapping[lengths[j]->id];
            if((wi->minimum() == 0 || wj->minimum() == 0) && zeroIgnored) {
                string tmp = "or(eq(" + wi->_name + ",0),eq(" + wj->_name + ",0),le(add(" + xi->_name + "," + wi->_name + ")," +
                             xj->_name + "),le(add(" + xj->_name + "," + wj->_name + ")," + xi->_name + "))";
                manageIntension->intension(id, new Tree(tmp));
            } else {
                problem->addConstraint(new DisjunctiveVars(*problem, xi, xj, wi, wj));
            }
        }
}

void CosocoCallbacks::buildConstraintNoOverlap(string id, vector<vector<XVariable *>> &origins,
                                               vector<vector<XVariable *>> &lengths, bool zeroIgnored) {
    if(!zeroIgnored)
        throw runtime_error("K dim Nooverlap with zeroIgnored not yet supported");

    if(origins[0].size() == 3) {
        struct {
            string doit(Variable *a, Variable *b, Variable *c) {
                return "le(add(" + a->_name + "," + b->_name + ")," + c->_name + ")";
            }
        } le;

        for(unsigned int i = 0; i < origins.size(); i++) {
            for(unsigned int j = i + 1; j < origins.size(); j++) {
                Variable *xi = problem->mapping[origins[i][0]->id];
                Variable *xj = problem->mapping[origins[j][0]->id];

                Variable *yi = problem->mapping[origins[i][1]->id];
                Variable *yj = problem->mapping[origins[j][1]->id];

                Variable *zi = problem->mapping[origins[i][2]->id];
                Variable *zj = problem->mapping[origins[j][2]->id];

                Variable *wi = problem->mapping[lengths[i][0]->id];
                Variable *wj = problem->mapping[lengths[j][0]->id];

                Variable *hi = problem->mapping[lengths[i][1]->id];
                Variable *hj = problem->mapping[lengths[j][1]->id];

                Variable *di = problem->mapping[lengths[i][2]->id];
                Variable *dj = problem->mapping[lengths[j][2]->id];

                string tmp = "or(" + le.doit(xi, wi, xj) + "," + le.doit(xj, wj, xi) + "," + le.doit(yi, hi, yj) + "," +
                             le.doit(yj, hj, yi) + "," + le.doit(zi, di, zj) + "," + le.doit(zj, dj, zi) + ")";
                buildConstraintIntension(id, new Tree(tmp));
            }
        }
        return;
    }


    for(unsigned int i = 0; i < origins.size(); i++) {
        for(unsigned int j = i + 1; j < origins.size(); j++) {
            string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
            buildVariableInteger(auxVar, 0, 3);
            Variable *aux = problem->mapping[auxVar];
            Variable *xi  = problem->mapping[origins[i][0]->id];
            Variable *xj  = problem->mapping[origins[j][0]->id];
            Variable *yi  = problem->mapping[origins[i][1]->id];
            Variable *yj  = problem->mapping[origins[j][1]->id];
            Variable *wi  = problem->mapping[lengths[i][0]->id];
            Variable *wj  = problem->mapping[lengths[j][0]->id];
            Variable *hi  = problem->mapping[lengths[i][1]->id];
            Variable *hj  = problem->mapping[lengths[j][1]->id];


            problem->addConstraint(new Disjunctive2DVar(*problem, xi, xj, yi, yj, wi, wj, hi, hj, aux));
        }
    }
}


void CosocoCallbacks::buildConstraintNoOverlap(string id, vector<vector<XVariable *>> &origins, vector<vector<int>> &lengths,
                                               bool zeroIgnored) {
    if(!zeroIgnored)
        throw runtime_error("K dim Nooverlap with zeroIgnored not yet supported");
    assert(origins.size() == lengths.size() && origins[0].size() == 2);
    if(true) {
        vars.clear();
        vec<int>        w, h;
        vec<Variable *> X, Y;
        w.growTo(lengths.size());
        h.growTo(lengths.size());
        for(unsigned int i = 0; i < lengths.size(); i++) {
            w[i] = lengths[i][0];
            h[i] = lengths[i][1];
        }
        for(unsigned int i = 0; i < origins.size(); i++) {
            X.push(problem->mapping[origins[i][0]->id]);
            Y.push(problem->mapping[origins[i][1]->id]);
        }
        problem->addConstraint(new NoOverlap(*problem, X, w, Y, h));
    }
    for(unsigned int i = 0; i < origins.size(); i++) {
        for(unsigned int j = i + 1; j < origins.size(); j++) {
            Variable *x1 = problem->mapping[origins[i][0]->id];
            Variable *x2 = problem->mapping[origins[j][0]->id];
            Variable *y1 = problem->mapping[origins[i][1]->id];
            Variable *y2 = problem->mapping[origins[j][1]->id];
            int       wi = lengths[i][0], wj = lengths[j][0];
            int       hi = lengths[i][1], hj = lengths[j][1];
            if(x1->maximum() + wi <= x2->minimum() || x2->maximum() + wj <= x1->minimum())
                continue;
            if(y1->maximum() + hi <= y2->minimum() || y2->maximum() + hj <= y1->minimum())
                continue;

            string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
            buildVariableInteger(auxVar, 0, 3);
            Variable *aux = problem->mapping[auxVar];
            problem->addConstraint(new Disjunctive2D(*problem, x1, x2, y1, y2, lengths[i][0], lengths[j][0], lengths[i][1], lengths[j][1], aux));
        }
    }
    // Add redundant constraint
    vector<XVariable *> ox, oy;
    vector<int>         lx, ly;
    for(unsigned int i = 0; i < origins.size(); i++) {
        ox.push_back(origins[i][0]);
        lx.push_back(lengths[i][0]);
        oy.push_back(origins[i][1]);
        ly.push_back(lengths[i][1]);
    }
    int minX = INT_MAX, minY = INT_MAX, maxX = INT_MIN, maxY = INT_MIN;
    for(unsigned int i = 0; i < origins.size(); i++) {
        minX = std::min(minX, ox[i]->domain->minimum());
        minY = std::min(minY, oy[i]->domain->minimum());
        maxX = std::max(maxX, ox[i]->domain->maximum() + lx[i]);
        maxY = std::max(maxY, oy[i]->domain->maximum() + ly[i]);
    }
    // string id, vector<XVariable *> &origins, vector<int> &lengths,
    //                                                vector<int> &heights, XCondition &xc)

    XCondition xc;
    xc.op  = LE;
    xc.val = maxY - minY;
    // string id, vector<XVariable *> &origins, vector<int> &lengths,
    //                                             vector<int> &heights, XCondition &xc
    buildConstraintCumulative(id, ox, lx, ly, xc);
    xc.val = maxX - minX;
    buildConstraintCumulative(id, oy, ly, lx, xc);

    return;


    /*for(unsigned int i = 0; i < origins.size(); i++) {
        for(unsigned int j = i + 1; j < origins.size(); j++) {
            string le1 = "le(add(" + origins[i][0]->id + "," + std::to_string(lengths[i][0]) + ")," + origins[j][0]->id +
    ")"; string le2 = "le(add(" + origins[j][0]->id + "," + std::to_string(lengths[j][0]) + ")," + origins[i][0]->id +
    ")";

            string le3 = "le(add(" + origins[i][1]->id + "," + std::to_string(lengths[i][1]) + ")," + origins[j][1]->id +
    ")"; string le4 = "le(add(" + origins[j][1]->id + "," + std::to_string(lengths[j][1]) + ")," + origins[i][1]->id +
    ")";

            string tmp = "or(" + le1 + "," + le2 + "," + le3 + "," + le4 + ")";
            // intension(or(le(add(x1, w1), x2), le(add(x2, w2), x1), le(add(y1, h1), y2), le(add(y2, h2), y1)));
            buildConstraintIntension(id, new XCSP3Core::Tree(tmp));
            // exit(1);
        }
    }*/
}

void CosocoCallbacks::buildConstraintNoOverlap(string id, vector<vector<XVariable *>> &origins, vector<XVariable *> &varLengths,
                                               vector<int> &intLengths, bool zeroIgnored) {
    vector<vector<XVariable *>> lengths;
    for(unsigned int i = 0; i < varLengths.size(); i++) {
        lengths.push_back(vector<XVariable *>());
        lengths.back().push_back(varLengths[i]);
        string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
        buildVariableInteger(auxVar, intLengths[i], intLengths[i]);
        lengths.back().push_back(new XVariable(auxVar, NULL));
    }
    buildConstraintNoOverlap(id, origins, lengths, zeroIgnored);
}

void CosocoCallbacks::buildConstraintCumulative(string id, vector<XVariable *> &origins, vector<int> &lengths,
                                                vector<int> &heights, XCondition &xc) {
    vars.clear();
    vec<int> h, l;
    vector2vec(lengths);
    vals.copyTo(l);
    vector2vec(heights);
    vals.copyTo(h);
    toMyVariables(origins, vars);
    if(xc.operandType == VARIABLE)
        problem->addConstraint(new CumulativeVariablesC(*problem, vars, l, h, problem->mapping[xc.var]));
    else
        problem->addConstraint(new Cumulative(*problem, vars, vars, l, h, xc.val));
}


void CosocoCallbacks::buildConstraintCumulative(string id, vector<XVariable *> &origins, vector<int> &lengths,
                                                vector<XVariable *> &varHeights, XCondition &xc) {
    vars.clear();
    vec<int>        l;
    vec<Variable *> myvarHeights;

    vector2vec(lengths);
    vals.copyTo(l);
    toMyVariables(varHeights, myvarHeights);
    toMyVariables(origins, vars);
    if(xc.operandType == VARIABLE)
        problem->addConstraint(new CumulativeVariablesHLimitV(*problem, vars, l, myvarHeights, problem->mapping[xc.var]));
    else
        problem->addConstraint(new CumulativeVariablesH(*problem, vars, l, myvarHeights, xc.val));
}


void CosocoCallbacks::buildConstraintCumulative(string id, vector<XVariable *> &origins, vector<XVariable *> &varlengths,
                                                vector<int> &h, XCondition &xc) {
    vars.clear();
    vec<int>        heights;
    vec<Variable *> myvarwidths;

    vector2vec(h);
    vals.copyTo(heights);
    toMyVariables(varlengths, myvarwidths);
    toMyVariables(origins, vars);
    if(xc.operandType == VARIABLE) {
        throw std::runtime_error("Cumulative with variable lenghts and condition variable is not yet implemented");
    } else
        problem->addConstraint(new CumulativeVariablesW(*problem, vars, myvarwidths, heights, xc.val));
}


void CosocoCallbacks::buildConstraintCumulative(string id, vector<XVariable *> &origins, vector<XVariable *> &varwidths,
                                                vector<XVariable *> &varheights, XCondition &xc) {
    vars.clear();
    vec<Variable *> myvarwidths, myvarheights;

    toMyVariables(varwidths, myvarwidths);
    toMyVariables(varheights, myvarheights);
    toMyVariables(origins, vars);
    if(xc.operandType == VARIABLE) {
        problem->addConstraint(new CumulativeVariablesHWC(*problem, vars, myvarwidths, myvarheights, problem->mapping[xc.var]));
    } else
        problem->addConstraint(new CumulativeVariablesHW(*problem, vars, myvarwidths, myvarheights, xc.val));
}


void CosocoCallbacks::buildConstraintBinPacking(string id, vector<XVariable *> &list, vector<int> &sizes, XCondition &cond) {
    vars.clear();
    toMyVariables(list, vars);
    if(Variable::haveSameDomainType(vars) == false) {
        throw std::runtime_error("Bin packing with different domain types for items is not yet implemented");
    }
    vec<int> s;
    vector2vec(sizes);
    vals.copyTo(s);

    if(cond.operandType == VARIABLE)
        throw std::runtime_error("Bin packing with variable in condition is not yet supported");
    if(cond.op != LE && cond.op != LT)
        throw std::runtime_error("Bin packing with condition not LE/LT is not yet supported");
    vec<int> limits;

    limits.growTo(vars[0]->domain.maxSize(), cond.val - (cond.op == LT ? 1 : 0));
    problem->addConstraint(new BinPacking(*problem, vars, s, limits));
}


void CosocoCallbacks::buildConstraintBinPacking(string id, vector<XVariable *> &list, vector<int> &sizes, vector<int> &capacities,
                                                bool load) {
    vec<int> s, c;
    vector2vec(sizes);
    vals.copyTo(s);
    vector2vec(capacities);
    vals.copyTo(c);
    vars.clear();
    toMyVariables(list, vars);
    if(Variable::haveSameDomainType(vars) == false) {
        throw std::runtime_error("Bin packing with different domain types for items is not yet implemented");
    }
    if(load) {
        vec<Variable *> loads;
        for(int cap : capacities) {
            string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";
            buildVariableInteger(auxVar, cap, cap);
            loads.push(problem->variables.last());
        }
        problem->addConstraint(new BinPackingLoad(*problem, vars, s, loads));
    } else
        problem->addConstraint(new BinPacking(*problem, vars, s, c));
}

void CosocoCallbacks::buildConstraintBinPacking(string id, vector<XVariable *> &list, vector<int> &sizes,
                                                vector<XVariable *> &capacities, bool load) {
    vec<int> s;
    vector2vec(sizes);
    vals.copyTo(s);
    vars.clear();
    toMyVariables(list, vars);
    vec<Variable *> loads;
    toMyVariables(capacities, loads);
    if(load) {
        problem->addConstraint(new BinPackingLoad(*problem, vars, s, loads));
    } else {
        set<int> b;
        for(Variable *x : vars)
            for(int idv : x->domain) b.insert(x->domain.toVal(idv));
        vector<int> bins;
        bins.assign(b.begin(), b.end());
        for(int bin : bins) {
            vector<Tree *> trees;
            for(XVariable *x : list) trees.push_back(new Tree("eq(" + x->id + "," + std::to_string(bin) + ")"));
            XCondition xc;
            xc.op          = LE;
            xc.operandType = VARIABLE;
            xc.var         = capacities[bin]->id;
            buildConstraintSum(id, trees, sizes, xc);
        }
    }
}

void CosocoCallbacks::buildConstraintBinPacking(string id, vector<XVariable *> &list, vector<int> &sizes,
                                                vector<XCondition> &conditions, int startindex) {
    for(XCondition &xc : conditions) {
        if(xc.operandType != VARIABLE && xc.op != EQ)
            throw std::runtime_error("Bin packing with all condiions not EQ=VAR is not yet implemented");
    }
    vars.clear();
    vec<int> s;
    vector2vec(sizes);
    vals.copyTo(s);
    toMyVariables(list, vars);
    vec<Variable *> loads;
    for(XCondition &xc : conditions) loads.push(problem->mapping[xc.var]);
    problem->addConstraint(new BinPackingLoad(*problem, vars, s, loads));
}

//--------------------------------------------------------------------------------------
// Instantiation constraint
//--------------------------------------------------------------------------------------

void CosocoCallbacks::buildConstraintInstantiation(string id, vector<XVariable *> &list, vector<int> &values) {
    for(unsigned int i = 0; i < list.size(); i++) {
        vec<int> value;
        if(values[i] == STAR)
            continue;
        value.push(values[i]);
        problem->addConstraint(new Unary(*problem, problem->mapping[list[i]->id], value, true));
    }
}


void CosocoCallbacks::buildConstraintPrecedence(string id, vector<XVariable *> &list, vector<int> values, bool covered) {
    toMyVariables(list);
    problem->addConstraint(new Precedence(*problem, vars, vector2vec(values), covered));
}

void CosocoCallbacks::buildConstraintPrecedence(string id, vector<XVariable *> &list, bool covered) {
    toMyVariables(list);
    std::set<int> values;
    for(Variable *x : vars) {
        for(int idv : x->domain) values.insert(x->domain.toVal(idv));
    }
    vec<int> tmp;
    for(int v : values) tmp.push(v);
    problem->addConstraint(new Precedence(*problem, vars, tmp, covered));
}

void CosocoCallbacks::buildConstraintKnapsack(string id, vector<XVariable *> &list, vector<int> &weights, vector<int> &profits,
                                              XCondition weightsCondition, XCondition &profitCondition) {
    buildConstraintSum(id, list, weights, weightsCondition);
    buildConstraintSum(id, list, profits, profitCondition);
}


void CosocoCallbacks::buildConstraintFlow(string id, vector<XVariable *> &list, vector<int> &balance, vector<int> &weights,
                                          vector<vector<int>> &arcs, XCondition &xc) {
    std::set<int> set;
    toMyVariables(list);
    for(auto &arc : arcs) {
        set.insert(arc[0]);
        set.insert(arc[1]);
    }
    vec<int> nodes;
    for(int v : set) nodes.push(v);

    int sm = nodes[0];

    vec<vec<Variable *>> preds(nodes.size());
    vec<vec<Variable *>> succs(nodes.size());

    for(unsigned int i = 0; i < arcs.size(); i++) {
        preds[arcs[i][1] - sm].push(vars[i]);
        succs[arcs[i][0] - sm].push(vars[i]);
    }
    vec<Variable *> tmp;
    for(int i = 0; i < nodes.size(); i++) {
        tmp.clear();
        succs[i].copyTo(tmp);
        tmp.extend(preds[i]);
        vec<int> coeffs;
        coeffs.growTo(succs[i].size(), 1);
        for(int j = 0; j < preds[i].size(); j++) coeffs.push(-1);
        createSum(tmp, coeffs, balance[i], EQ);
    }
    buildConstraintSum(id, list, weights, xc);
}


//--------------------------------------------------------------------------------------
// Objectives
//--------------------------------------------------------------------------------------

void CosocoCallbacks::buildObjectiveMinimizeExpression(string expr) {
    string tmp = "le(" + expr + ",0)";
    buildConstraintIntension("objective", new XCSP3Core::Tree(tmp));

    auto *po = dynamic_cast<OptimizationProblem *>(problem);
    po->type = OptimisationType::Minimize;
    auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
    po->addObjectiveUB(oc, true);
}


void CosocoCallbacks::buildObjectiveMaximizeExpression(string expr) {
    string tmp = "ge(" + expr + ",0)";   // Fake value
    buildConstraintIntension("objective", new XCSP3Core::Tree(tmp));
    auto *po = dynamic_cast<OptimizationProblem *>(problem);
    po->type = OptimisationType::Maximize;
    auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
    assert(oc != nullptr);
    po->addObjectiveLB(oc, true);
}

void CosocoCallbacks::buildObjectiveMinimizeVariable(XVariable *x) {
    problem->addConstraint(new LEUnary(*problem, problem->mapping[x->id], 0));
    auto *po = dynamic_cast<OptimizationProblem *>(problem);
    po->type = OptimisationType::Minimize;
    auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
    po->addObjectiveUB(oc, true);
}

void CosocoCallbacks::buildObjectiveMaximizeVariable(XVariable *x) {
    problem->addConstraint(new GEUnary(*problem, problem->mapping[x->id], 0));
    auto *po = dynamic_cast<OptimizationProblem *>(problem);
    po->type = OptimisationType::Maximize;
    auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
    po->addObjectiveLB(oc, true);
}


void CosocoCallbacks::buildObjectiveMinimize(ExpressionObjective type, vector<XVariable *> &list) {
    toMyVariables(list);
    bool sumboolean = true;

    if(type == SUM_O) {
        toMyVariables(list);
        for(Variable *x : vars)
            if(x->minimum() != 0 || x->maximum() != 1) {
                sumboolean = false;
                break;
            }
        if(sumboolean) {
            auto *po = dynamic_cast<OptimizationProblem *>(problem);
            po->type = Minimize;
            problem->addConstraint(new SumBooleanLE(*problem, vars, INT_MAX));
            auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
            po->addObjectiveUB(oc, true);
            return;
        }
    }
    vector<int> coeffs;
    coeffs.assign(list.size(), 1);
    buildObjectiveMinimize(type, list, coeffs);
}


void CosocoCallbacks::buildObjectiveMaximize(ExpressionObjective type, vector<XVariable *> &list) {
    toMyVariables(list);
    bool sumboolean = true;
    if(type == SUM_O) {
        toMyVariables(list);
        for(Variable *x : vars)
            if(x->minimum() != 0 || x->maximum() != 1) {
                sumboolean = false;
                break;
            }
        if(sumboolean) {
            auto *po = dynamic_cast<OptimizationProblem *>(problem);
            po->type = Maximize;
            problem->addConstraint(new SumBooleanGE(*problem, vars, INT_MIN));
            auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
            po->addObjectiveLB(oc, true);
            return;
        }
    }

    vector<int> coeffs;
    coeffs.assign(list.size(), 1);
    buildObjectiveMaximize(type, list, coeffs);
}


void CosocoCallbacks::buildObjectiveMinimize(ExpressionObjective type, vec<Variable *> &variables, vector<int> &origcoeffs) {
    auto *po = static_cast<OptimizationProblem *>(problem);
    po->type = Minimize;


    switch(type) {
        case EXPRESSION_O:
            break;   // useless, want to discard warning
        case SUM_O: {
            // Change optim type because LE->GE in Sum
            po->type           = OptimisationType::Maximize;
            invertOptimization = true;

            createSum(variables, vector2vec(origcoeffs), INT_MAX, LE);
            auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
            po->addObjectiveLB(oc, true);
            break;
        }
        case PRODUCT_O:
            throw runtime_error("Objective product not yet supported");
            break;
        case MINIMUM_O: {
            problem->addConstraint(new MinimumConstantLE(*problem, variables, INT_MAX));
            auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
            po->addObjectiveUB(oc, true);
            break;
        }
        case MAXIMUM_O: {
            problem->addConstraint(new MaximumConstantLE(*problem, variables, INT_MAX));
            auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
            po->addObjectiveUB(oc, true);
            break;
        }
        case NVALUES_O: {
            problem->addConstraint(new NValuesLEK(*problem, variables, variables.size()) + 1);
            auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
            po->addObjectiveUB(oc, true);
            break;
        }
        case LEX_O:
            throw runtime_error("Objective expression not yet supported");
            break;
    }
}


void CosocoCallbacks::buildObjectiveMinimize(ExpressionObjective type, vector<XVariable *> &list, vector<int> &origcoeffs) {
    toMyVariables(list, vars);
    bool sumboolean = true;
    if(type == SUM_O) {
        for(Variable *x : vars)
            if(x->minimum() != 0 || x->maximum() != 1) {
                sumboolean = false;
                break;
            }
        for(int l : origcoeffs)
            if(l != 1)
                sumboolean = false;
        if(sumboolean) {
            auto *po = dynamic_cast<OptimizationProblem *>(problem);
            po->type = Minimize;
            problem->addConstraint(new SumBooleanLE(*problem, vars, INT_MAX));
            auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
            po->addObjectiveUB(oc, true);
            return;
        }
    }

    buildObjectiveMinimize(type, vars, origcoeffs);
}


void CosocoCallbacks::buildObjectiveMaximize(ExpressionObjective type, vec<Variable *> &variables, vector<int> &origcoeffs) {
    auto *po = dynamic_cast<OptimizationProblem *>(problem);
    po->type = Maximize;

    switch(type) {
        case EXPRESSION_O:
            break;   // useless, want to discard warning
        case SUM_O: {
            createSum(variables, vector2vec(origcoeffs), INT_MIN, GE);
            break;
        }
        case PRODUCT_O:
            throw runtime_error("Objective product not yet supported");
            break;
        case MINIMUM_O:
            problem->addConstraint(new MinimumConstantGE(*problem, variables, INT_MIN));
            break;
        case MAXIMUM_O:
            problem->addConstraint(new MaximumConstantGE(*problem, variables, INT_MIN));
            break;
        case NVALUES_O:
            throw runtime_error("Objective expression not yet supported");
            break;
        case LEX_O:
            throw runtime_error("Objective expression not yet supported");
            break;
    }
    auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
    po->addObjectiveLB(oc, true);
}


void CosocoCallbacks::buildObjectiveMaximize(ExpressionObjective type, vector<XVariable *> &list, vector<int> &origcoeffs) {
    toMyVariables(list, vars);
    bool sumboolean = true;
    if(type == SUM_O) {
        toMyVariables(list);
        for(Variable *x : vars)
            if(x->minimum() != 0 || x->maximum() != 1) {
                sumboolean = false;
                break;
            }
        for(int l : origcoeffs)
            if(l != 1)
                sumboolean = false;
        if(sumboolean) {
            auto *po = dynamic_cast<OptimizationProblem *>(problem);
            po->type = Maximize;
            problem->addConstraint(new SumBooleanGE(*problem, vars, INT_MIN));
            auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
            po->addObjectiveLB(oc, true);
            return;
        }
    }

    buildObjectiveMaximize(type, vars, origcoeffs);
}


void CosocoCallbacks::createAuxiliaryVariablesAndExpressions(vector<Tree *> &trees, vector<string> &auxiliaryVariables) {
    set<int>                   values;
    std::map<std::string, int> tuple;

    for(Tree *tree : trees) {
        string predicate = tree->toString();
        if(expressionsToAuxiliaryVariables.find(predicate) !=
           expressionsToAuxiliaryVariables.end()) {   // The aux = expression already exists
            auxiliaryVariables.push_back(expressionsToAuxiliaryVariables[predicate]);
            continue;
        }
        if(verbose)
            std::cout << "Creating auxiliary variable for " << predicate << std::endl;
        if(problem->mapping.find(predicate) == problem->mapping.end()) {   // This is a real expression
            string auxVar = "__av" + std::to_string(auxiliaryIdx++) + "__";

            if(problem->mapping.find(auxVar) != problem->mapping.end())
                throw runtime_error("Problem during creation of aux vars");
            auxiliaryVariables.push_back(auxVar);
            expressionsToAuxiliaryVariables[predicate] = auxVar;

            if(tree->listOfVariables.size() == 1 && XCSP3Core::isPredicateOperator(tree->root->type) == false) {
                // Add this part.
                Variable             *x = problem->mapping[tree->listOfVariables[0]];
                std::set<int>         values;
                std::map<string, int> tuple;
                for(int idv : x->domain) {
                    tuple[x->_name] = x->domain.toVal(idv);
                    values.insert(tree->evaluate(tuple));
                }
                std::vector<int> v(values.begin(), values.end());
                buildVariableInteger(auxVar, v);
            } else {
                Range r = possibleValuesForExpressionInRange(tree->root);
                buildVariableInteger(auxVar, r.min, r.max);
            }
            // Create the constraint auxVar = tree[i]
            // idem core duplication is done in the variable
            string tmp = "eq(" + auxVar + "," + predicate + ")";
            buildConstraintIntension("auxConstraint__" + std::to_string(auxiliaryIdx), new Tree(tmp));
            // std::cout << tmp << std::endl;

        } else {   // The expresison is just a variable
            auxiliaryVariables.push_back(predicate);
        }
    }
}


void CosocoCallbacks::buildObjectiveMinimize(ExpressionObjective type, vector<Tree *> &trees, vector<int> &coefs) {
    bool allOne = true;
    for(int c : coefs)
        if(c != 1)
            allOne = false;
    if(type == SUM_O && allOne) {
        vector<Node *> parameters;
        for(Tree *t : trees) parameters.push_back(t->root);
        if(matchParams(parameters)) {
            vec<Cosoco::BasicNode *> nodes;
            vec<Variable *>          vars;
            createArrays(parameters, vars, nodes);
            problem->addConstraint(new SumBooleanGenLE(*problem, nodes, vars, INT_MAX));
            auto *po = dynamic_cast<OptimizationProblem *>(problem);
            po->type = Minimize;
            auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
            po->addObjectiveUB(oc, true);
            return;
        }
    }
    vector<string> auxiliaryVariables;
    startToParseObjective = false;
    createAuxiliaryVariablesAndExpressions(trees, auxiliaryVariables);
    startToParseObjective = true;
    // Create the new objective
    // core duplication is here
    vars.clear();
    for(auto &auxiliaryVariable : auxiliaryVariables) vars.push(problem->mapping[auxiliaryVariable]);
    buildObjectiveMinimize(type, vars, coefs);
}


void CosocoCallbacks::buildObjectiveMaximize(ExpressionObjective type, vector<Tree *> &trees, vector<int> &coefs) {
    bool allOne = true;
    for(int c : coefs)
        if(c != 1)
            allOne = false;
    if(type == SUM_O && allOne) {
        vector<Node *> parameters;
        for(Tree *t : trees) parameters.push_back(t->root);
        if(matchParams(parameters)) {
            vec<Cosoco::BasicNode *> nodes;
            vec<Variable *>          vars;
            createArrays(parameters, vars, nodes);
            problem->addConstraint(new SumBooleanGenGE(*problem, nodes, vars, INT_MIN));
            auto *po = dynamic_cast<OptimizationProblem *>(problem);
            po->type = Maximize;
            auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
            po->addObjectiveLB(oc, true);
            return;
        }
    }

    vector<string> auxiliaryVariables;
    startToParseObjective = false;
    createAuxiliaryVariablesAndExpressions(trees, auxiliaryVariables);
    startToParseObjective = false;

    // core duplication is here
    vars.clear();
    for(auto &auxiliaryVariable : auxiliaryVariables) vars.push(problem->mapping[auxiliaryVariable]);
    buildObjectiveMaximize(type, vars, coefs);
}


void CosocoCallbacks::buildObjectiveMinimize(ExpressionObjective type, vector<XVariable *> &list, vector<XVariable *> &coefs) {
    auto *po = static_cast<OptimizationProblem *>(problem);
    po->type = OptimisationType::Minimize;
    switch(type) {
        case SUM_O: {
            vector<Tree *> trees;
            for(unsigned int i = 0; i < list.size(); i++)
                trees.push_back(new Tree("mul(" + list[i]->id + "," + coefs[i]->id + ")"));
            vector<int> c;
            c.assign(trees.size(), -1);
            po->type           = OptimisationType::Maximize;
            invertOptimization = true;
            XCondition xc;
            xc.op          = GE;
            xc.operandType = INTEGER;
            xc.val         = INT_MIN;
            buildConstraintSum("objective", trees, c, xc);
            auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
            std::cout << problem->constraints.last()->type << std::endl;
            po->addObjectiveLB(oc, true);
            break;
        }
        default:
            throw runtime_error("Objective expression without sum and variables coeffs not yet supported");
    }
}


void CosocoCallbacks::buildObjectiveMaximize(ExpressionObjective type, vector<XVariable *> &list, vector<XVariable *> &coefs) {
    auto *po = dynamic_cast<OptimizationProblem *>(problem);
    po->type = OptimisationType::Maximize;
    toMyVariables(list);
    vec<Variable *> c;
    toMyVariables(coefs, c);
    switch(type) {
        case SUM_O: {
            XCondition xc;
            xc.op          = GE;
            xc.operandType = INTEGER;
            xc.val         = INT_MIN;
            buildConstraintSum("objective", list, coefs, xc);
            break;
        }
        default:
            throw runtime_error("Objective expression without sum and variables coeffs not yet supported");
    }
    auto *oc = dynamic_cast<ObjectiveConstraint *>(problem->constraints.last());
    po->addObjectiveLB(oc, true);
}


void CosocoCallbacks::buildObjectiveMinimize(ExpressionObjective type, vector<Tree *> &trees) {
    vector<int> coeffs;
    coeffs.assign(trees.size(), 1);
    buildObjectiveMinimize(type, trees, coeffs);
}


void CosocoCallbacks::buildObjectiveMaximize(ExpressionObjective type, vector<Tree *> &trees) {
    vector<int> coeffs;
    coeffs.assign(trees.size(), 1);
    buildObjectiveMaximize(type, trees, coeffs);
}

void CosocoCallbacks::buildObjectiveMinimize(ExpressionObjective type, vector<Tree *> &trees, vector<XVariable *> &coefs) {
    std::cout << "s UNSUPPORTED";
    exit(1);
}

void CosocoCallbacks::buildObjectiveMaximize(ExpressionObjective type, vector<Tree *> &trees, vector<XVariable *> &coefs) {
    std::cout << "s UNSUPPORTED";
    exit(1);
}
void CosocoCallbacks::buildAnnotationDecision(vector<XVariable *> &list) { toMyVariables(list, decisionVariables); }

//--------------------------------------------------------------------------------------
// Helper methods (replaces FactoryConstraints for complex cases)
//--------------------------------------------------------------------------------------

Constraint *CosocoCallbacks::newExtensionConstraint(vec<Variable *> &vars, vec<vec<int>> &tuples, bool isSupport,
                                                    bool hasStar) {
    Extension *ctr = nullptr;

    if(tuples.size() == 1 && isSupport == false) {
        problem->addConstraint(new NoGood(*problem, vars, tuples[0]));
        return nullptr;
    }
    if(vars.size() == 2) {
        int max_size = vars[0]->size() > vars[1]->size() ? vars[0]->size() : vars[1]->size();
        if(isSupport && max_size > options::intConstants["large_bin_extension"])
            ctr = new BinaryExtensionSupport(*problem, isSupport, vars[0], vars[1]);
        else
            ctr = new BinaryExtension(*problem, isSupport, vars[0], vars[1]);
    } else {
        if(isSupport) {
            if(tuples.size() < options::intConstants["smallNbTuples"])
                ctr = new STR0(*problem, vars, tuples.size());
            else {
                if(hasStar == false && Variable::sumDomainSize(vars) < options::intOptions["ct"].value)
                    ctr = new CompactTable(*problem, vars, tuples.size());
                else
                    ctr = new ShortSTR2(*problem, vars, tuples.size());
            }
        } else {
            assert(hasStar == false);
            ctr = new STRNeg(*problem, vars, tuples.size());
        }
    }
    for(auto &tuple : tuples) ctr->addTuple(tuple);
    ctr->hasStar = hasStar;
    return ctr;
}

void CosocoCallbacks::createExtension(vec<Variable *> &vars, vec<vec<int>> &tuples, bool isSupport, bool hasStar) {
    Constraint *c = newExtensionConstraint(vars, tuples, isSupport, hasStar);
    if(c == nullptr)
        return;
    problem->addConstraint(c);
}

void CosocoCallbacks::createExtensionAs(vec<Variable *> &vars, Constraint *c) {
    Extension *ctr            = nullptr;
    auto      *sameConstraint = (Extension *)c;
    assert(sameConstraint->scope.size() == vars.size());
    problem->nbExtensionsSharded++;
    if(vars.size() == 1) {
        problem->addConstraint(new Unary(*problem, vars[0], ((Unary *)problem->constraints.last())->values,
                                          ((Unary *)problem->constraints.last())->areSupports));
        return;
    }
    auto *noGood = dynamic_cast<NoGood *>(c);
    if(noGood != nullptr) {
        problem->addConstraint(new NoGood(*problem, vars, noGood->tuple));
        return;
    }
    if(vars.size() == 2) {
        int max_size = vars[0]->size() > vars[1]->size() ? vars[0]->size() : vars[1]->size();
        if(sameConstraint->isSupport && max_size > options::intConstants["large_bin_extension"])
            ctr = new BinaryExtensionSupport(*problem, sameConstraint->isSupport, vars[0], vars[1],
                                             dynamic_cast<BinaryExtensionSupport *>(sameConstraint));
        else
            ctr = new BinaryExtension(*problem, sameConstraint->isSupport, vars[0], vars[1], (BinaryExtension *)sameConstraint);
    }
    if(vars.size() > 2) {
        if(sameConstraint->isSupport) {
            if(static_cast<int>(sameConstraint->nbTuples()) < options::intConstants["smallNbTuples"])
                ctr = new STR0(*problem, vars, sameConstraint->tuples);
            else {
                if(sameConstraint->hasStar == false && Variable::maxDomainSize(vars) < options::intOptions["ct"].value)
                    ctr = new CompactTable(*problem, vars, sameConstraint->tuples);
                else
                    ctr = new ShortSTR2(*problem, vars, sameConstraint->tuples);
            }
        } else
            ctr = new STRNeg(*problem, vars, sameConstraint->tuples);
    }
    ctr->hasStar = sameConstraint->hasStar;
    problem->addConstraint(ctr);
}

void CosocoCallbacks::createAllDiff(vec<Variable *> &vars) {
    if(vars.size() == 2) {
        problem->addConstraint(new DiffXY(*problem, vars[0], vars[1]));
        return;
    }
    int nb = 0;
    for(Variable *x : vars)
        if(x->size() > 2 * vars.size())
            nb++;
    if(nb * 4 > 3 * vars.size()) {
        problem->addConstraint(new AllDifferentWeak(*problem, vars));
        return;
    }
    problem->addConstraint(new AllDifferentAC(*problem, vars));
}

void CosocoCallbacks::createAllEqual(vec<Variable *> &vars) {
    for(int i = 0; i < vars.size() - 1; i++) {
        if(vars[i] == vars[i + 1])
            continue;
        problem->addConstraint(new Cosoco::EQ(*problem, vars[i], vars[i + 1]));
    }
}

void CosocoCallbacks::createSumSimple(vec<Variable *> &vars, long l, OrderType order) {
    int multiple = false;
    for(int i = 0; i < vars.size(); i++)
        for(int j = i + 1; j < vars.size(); j++)
            if(vars[i]->idx == vars[j]->idx) { multiple = true; break; }
    if(multiple) {
        vec<int> coeffs;
        coeffs.growTo(vars.size(), 1);
        return createSum(vars, coeffs, l, order);
    }
    if(order == LT) { order = LE; l--; }
    if(order == GT) { order = GE; l++; }
    if(order == LE) problem->addConstraint(new SumSimpleLE(*problem, vars, l));
    if(order == GE) problem->addConstraint(new SumSimpleGE(*problem, vars, l));
    if(order == OrderType::EQ) problem->addConstraint(new SumSimpleEQ(*problem, vars, l));
}

void CosocoCallbacks::createSum(vec<Variable *> &vars, vec<int> &coeffs, long l, OrderType order) {
    Sum *ctr = nullptr;
    if(vars.size() == 3 && l == 0 && order == OrderType::EQ) {
        if(coeffs[0] == 1 && coeffs[1] == 1 && coeffs[2] == -1) {
            problem->addConstraint(new Add3(*problem, vars[0], vars[1], vars[2]));
            return;
        }
        if(coeffs[0] == 1 && coeffs[1] == -1 && coeffs[2] == 1) {
            problem->addConstraint(new Add3(*problem, vars[0], vars[2], vars[1]));
            return;
        }
        if(coeffs[0] == -1 && coeffs[1] == 1 && coeffs[2] == 1) {
            problem->addConstraint(new Add3(*problem, vars[2], vars[1], vars[0]));
            return;
        }
    }
    if(order == LE || order == LT) {
        for(int i = 0; i < coeffs.size(); i++) coeffs[i] = -coeffs[i];
        l = -l;
    }
    vec<Variable *> vars2;
    vec<int>        coefs2;
    for(int i = 0; i < vars.size(); i++) {
        int pos = vars2.containsRank(vars[i]);
        if(pos == -1) { vars2.push(vars[i]); coefs2.push(coeffs[i]); }
        else coefs2[pos] += coeffs[i];
    }
    vars2.copyTo(vars);
    coefs2.copyTo(coeffs);
    for(int i = 0; i < vars.size(); i++) {
        int pos = i;
        for(int j = i + 1; j < vars.size(); j++)
            if(coeffs[j] < coeffs[pos]) pos = j;
        int tmp = coeffs[i]; coeffs[i] = coeffs[pos]; coeffs[pos] = tmp;
        Variable *x = vars[i]; vars[i] = vars[pos]; vars[pos] = x;
    }
    int i = 0, j = 0;
    for(; i < coeffs.size(); i++)
        if(coeffs[i] != 0) { coeffs[j] = coeffs[i]; vars[j++] = vars[i]; }
    coeffs.shrink(i - j);
    vars.shrink(i - j);
    switch(order) {
        case OrderType::LE: ctr = new SumWeightedGE(*problem, vars, coeffs, l); break;
        case OrderType::LT: ctr = new SumWeightedGE(*problem, vars, coeffs, l + 1); break;
        case OrderType::GE: ctr = new SumWeightedGE(*problem, vars, coeffs, l); break;
        case OrderType::GT: ctr = new SumWeightedGE(*problem, vars, coeffs, l + 1); break;
        case OrderType::IN: throw runtime_error("This is forbidden to construct a sum with IN operator");
        case OrderType::EQ: ctr = new SumWeightedEQ(*problem, vars, coeffs, l); break;
        case OrderType::NE: ctr = new SumNE(*problem, vars, coeffs, l); break;
        case NOTIN: break;
    }
    assert(ctr != nullptr);
    problem->addConstraint(ctr);
}

void CosocoCallbacks::createReification(Variable *x, Variable *y, Variable *z, ExpressionType op) {
    assert(x != y && x != z && y != z);
    if(op == OLE) { problem->addConstraint(new ReifLE(*problem, x, y, z)); return; }
    if(op == OLT) { problem->addConstraint(new ReifLT(*problem, x, y, z)); return; }
    if(op == OEQ) { problem->addConstraint(new ReifEQ(*problem, x, y, z)); return; }
    if(op == ONE) { problem->addConstraint(new ReifNE(*problem, x, y, z)); return; }
    assert(false);
}

void CosocoCallbacks::createMult(Variable *x, Variable *y, Variable *z) {
    vec<Variable *> scp;
    if(x == y) {
        scp.push(x); scp.push(z);
        vec<vec<int>> tuples;
        for(int idv : x->domain) {
            int v = x->domain.toVal(idv);
            if(z->containsValue(v * v)) {
                tuples.push();
                tuples.last().push(idv);
                tuples.last().push(z->domain.toIdv(v * v));
            }
        }
        createExtension(scp, tuples, true);
        return;
    }
    if(x == z) { printf("TODO : y = 1 in mult"); exit(1); }
    if(y == z) { printf("TODO : x = 1 in mult"); exit(1); }
    scp.push(x); scp.push(y); scp.push(z);
    vec<vec<int>> tuples;
    for(int idv : x->domain) {
        int v = x->domain.toVal(idv);
        for(int idvy : y->domain) {
            int v2 = y->domain.toVal(idvy);
            if(z->containsValue(v * v2)) {
                tuples.push();
                tuples.last().push(idv);
                tuples.last().push(idvy);
                tuples.last().push(z->domain.toIdv(v * v2));
            }
        }
    }
    createExtension(scp, tuples, true);
}

void CosocoCallbacks::createMinimumVariableEQ(vec<Variable *> &vars, Variable *value) {
    if(vars.contains(value)) {
        for(Variable *x : vars)
            if(x != value) problem->addConstraint(new Le(*problem, value, x, 0));
    } else
        problem->addConstraint(new MinimumVariableEQ(*problem, vars, value));
}

void CosocoCallbacks::createMaximumVariableEQ(vec<Variable *> &vars, Variable *value) {
    if(vars.contains(value)) {
        for(Variable *x : vars)
            if(x != value) problem->addConstraint(new Le(*problem, x, value, 0));
    } else
        problem->addConstraint(new MaximumVariableEQ(*problem, vars, value));
}

void CosocoCallbacks::createAllDiffExcept(vec<Variable *> &vars, vector<int> &except) {
    for(int i = 0; i < vars.size(); i++) {
        Variable *x1 = vars[i];
        for(int j = 0; j < i; j++) {
            Variable *x2 = vars[j];
            vec<vec<int>> tuples;
            for(int idv1 : x1->domain) {
                int v1 = x1->domain.toVal(idv1);
                if(std::find(except.begin(), except.end(), v1) != except.end()) continue;
                for(int idv2 : x2->domain) {
                    int v2 = x2->domain.toVal(idv2);
                    if(std::find(except.begin(), except.end(), v2) != except.end()) continue;
                    if(v1 == v2) {
                        tuples.push();
                        vec<int> &t = tuples.last();
                        t.push(idv1); t.push(idv2);
                    }
                }
            }
            vec<Variable *> varsInConstraint;
            varsInConstraint.push(x1); varsInConstraint.push(x2);
            createExtension(varsInConstraint, tuples, false, false);
        }
    }
}

void CosocoCallbacks::createChannel(vec<Variable *> &vars, int index) {
    assert(index == 0);
    createAllDiff(vars);
    for(int i = 0; i < vars.size(); i++)
        problem->addConstraint(new ElementConstant(*problem, vars, vars[i], i, 0 == 1));
}

void CosocoCallbacks::createChannelXY(vec<Variable *> &X, vec<Variable *> &Y, int startX, int startY) {
    for(int i = 0; i < X.size(); i++)
        problem->addConstraint(new ElementConstant(*problem, Y, X[i], i + startX, startY == 1));
}

void CosocoCallbacks::createLex(vec<Variable *> &vars1, vec<Variable *> &vars2, OrderType op) {
    if(op == OrderType::LE) problem->addConstraint(new Lexicographic(*problem, vars1, vars2, false));
    if(op == OrderType::LT) problem->addConstraint(new Lexicographic(*problem, vars1, vars2, true));
    if(op == OrderType::GE) problem->addConstraint(new Lexicographic(*problem, vars2, vars1, false));
    if(op == OrderType::GT) problem->addConstraint(new Lexicographic(*problem, vars2, vars1, true));
}

void CosocoCallbacks::createOrdered(vec<Variable *> &vars, vector<int> &lengths, OrderType op) {
    for(int i = 0; i < vars.size() - 1; i++) {
        int k = lengths.size() == 0 ? 0 : lengths[i];
        if(op == OrderType::LE) problem->addConstraint(new Le(*problem, vars[i], vars[i + 1], k));
        if(op == OrderType::LT) problem->addConstraint(new Lt(*problem, vars[i], vars[i + 1], k));
        if(op == OrderType::GE) problem->addConstraint(new Le(*problem, vars[i + 1], vars[i], -k));
        if(op == OrderType::GT) problem->addConstraint(new Lt(*problem, vars[i + 1], vars[i], -k));
    }
}

void CosocoCallbacks::createOrderedVars(vec<Variable *> &vars, vec<Variable *> &lengths, OrderType op) {
    for(int i = 0; i < vars.size() - 1; i++) {
        vec<int> coeffs; coeffs.push(1); coeffs.push(1); coeffs.push(-1);
        vec<Variable *> tmp; tmp.push(vars[i]); tmp.push(lengths[i]); tmp.push(vars[i + 1]);
        createSum(tmp, coeffs, 0, op);
    }
}

void CosocoCallbacks::createCardinality(vec<Variable *> &vars, vec<int> &values, vec<Occurs> &occurs) {
    if(occurs.size() != values.size())
        throw std::logic_error("Cardinality: Occurs and values must have the same size");
    if(occurs[0].type == OCCURS_INTEGER && vars.size() > 1000) {
        vec<int> occs;
        for(Occurs &o : occurs) occs.push(o.value);
        problem->addConstraint(new CardinalityWeak(*problem, vars, values, occs));
        return;
    }
    for(int i = 0; i < occurs.size(); i++) {
        if(occurs[i].type == OCCURS_INTEGER)
            problem->addConstraint(new ExactlyK(*problem, vars, occurs[i].value, values[i]));
        if(occurs[i].type == OCCURS_INTERVAL) {
            if(occurs[i].min > 0) problem->addConstraint(new AtLeastK(*problem, vars, occurs[i].min, values[i]));
            problem->addConstraint(new AtMostK(*problem, vars, occurs[i].max, values[i]));
        }
        if(occurs[i].type == OCCURS_VARIABLE)
            problem->addConstraint(new ExactlyKVariable(*problem, vars, occurs[i].x, values[i]));
    }
}

void CosocoCallbacks::createDistinctVectors(vec<Variable *> &list1, vec<Variable *> &list2) {
    vec<Variable *> scope;
    vec<int>        position;
    position.growTo(problem->nbVariables(), -1);
    for(Variable *x : list1) {
        if(position[x->idx] == -1) { scope.push(x); position[x->idx] = scope.size() - 1; }
    }
    for(Variable *x : list2) {
        if(position[x->idx] == -1) { scope.push(x); position[x->idx] = scope.size() - 1; }
    }
    vec<vec<int>> tuples;
    for(int i = 0; i < list1.size(); i++) {
        Variable *x = list1[i], *y = list2[i];
        if(x == y) continue;
        for(int idv1 : x->domain) {
            for(int idv2 : y->domain) {
                int v1 = x->domain.toVal(idv1), v2 = y->domain.toVal(idv2);
                if(v1 == v2) continue;
                tuples.push();
                vec<int> &tp = tuples.last();
                tp.growTo(scope.size(), STAR);
                tp[position[x->idx]] = idv1;
                tp[position[y->idx]] = idv2;
            }
        }
    }
    createExtension(scope, tuples, true, true);
}

void CosocoCallbacks::createSumScalarLE(vec<Variable *> &vars, vec<Variable *> &coeffs, long l) {
    problem->addConstraint(new SumScalarLEK(*problem, vars, coeffs, l));
}

void CosocoCallbacks::createSumScalarLEVar(vec<Variable *> &vars, vec<Variable *> &coeffs, Variable *z) {
    problem->addConstraint(new SumScalarLEVar(*problem, vars, coeffs, z));
}
