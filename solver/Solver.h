#ifndef SOLVER_H
#define SOLVER_H

#include <solver/observers/ObserverDomainReduction.h>
#include <solver/restarts/Restart.h>

#include "AbstractSolver.h"
#include "Profiling.h"
#include "Solution.h"
#include "heuristics/values/HeuristicVal.h"
#include "heuristics/variables/HeuristicVar.h"
#include "mtl/SparseSetCounter.h"
#include "mtl/SparseSetMultiLevel.h"
#include "mtl/SparseSetOfVariables.h"
#include "mtl/Vec.h"
#include "nogoods/NoGoodsEngine.h"
#include "observers/ObserverConflict.h"
#include "observers/ObserverDecision.h"

namespace Cosoco {
#define NBSTATS 3
enum GlobalStats { rootPropagations, uselessFilterCalls, restarts };

#define NBLOCALSTATS 4
enum OneRunStats { maxDepth, minDepth, sumDepth, nbConflicts };

class Restart;
class NoGoodsEngine;
class Profiling;

typedef struct {
    Variable *x;
    int       deletedValues;
} PickVariables;

class Solver : public AbstractSolver {
   public:
    // -- Hot: propagation inner loop (propagate / pickInQueue / addToQueue / filterConstraint) --
    SparseSetOfVariables queue;               // Propagation queue
    SparseSet            queue4Nogoods;       // The queue for nogood propagation (postpone nogoods prop)
    SparseSet            postponeFiltering;   // The filtering of these constraints is postponed after the fixed point
    SparseSetMultiLevel  entailedConstraints;
    vec<PickVariables>   pickVariables;                         // The set of picking variables history
    Constraint          *currentFilteredConstraint = nullptr;   // The constraint that is filtered
    int                  smallest_in_queue;                     // Smallest domain size in queue
    unsigned long        timestamp = 0;                         // Current timestamp

    // -- Hot: counters updated on every decision / conflict / propagation ----------------------
    uint64_t decisions = 0, conflicts = 0, propagations = 0, wrongDecisions = 0, nodes = 0;
    uint64_t filterCalls = 0;

    // -- Hot: decision / backtrack --------------------------------------------------------------
    vec<Variable *> trail;   // the trail of variables
    // Each level stores the SET variables of variables touched
    vec<int>             trail_lim;             // the limit for each level
    vec<int>             decisionVariablesId;   // The id of the decision variables
    SparseSetOfVariables unassignedVariables;   // The set of unassigned variables;
    SparseSetOfVariables decisionVariables;
    bool                 stopSearch = false;   // Stop the search usefull, in // with the optimizer
    long                 currentNbValues;

    // -- Heuristics ----------------------------------------------------------------------------
    HeuristicVar *heuristicVar;        // The heuristic to choose variables
    HeuristicVal *heuristicVal;        // The heuristic to choose values
    Restart      *restart = nullptr;   // The restart strategy

    // -- Cold: problem, solutions, stats, options ----------------------------------------------
    Problem &problem;        // The problem to solve
    vec<int> lastSolution;   // The last solution found
#ifdef COMPARESOLUTIONS
    vec<vec<int> > allSolutions;
#endif
    vec<uint64_t> statistics;                          // global statistics
    vec<int>      localstatistics;                     // local statistics: cleared at each restart
    vec<int>      uselessVariables;                    // Variables that are useless for the search
    int           displayStatsEveryConflicts = 1000;   // Display GlobalStats every conflicts
    Profiling    *profiling;
    bool          doProfiling;
    double        seed = 91648253;                  // A seed value
    int           displaySolution;                  // verbosity level for solutions (0: none, see option 'model')
    bool          checkSolution = true;             // Check solution or not
    int           nbDeletedValuesByAVariable;       // count the number of deleted values by a filtering on one variable
    Solution     *optimizationSolution = nullptr;   // Used to display best bound during the search.
    bool          warmStart;

    // -- Observers -----------------------------------------------------------------------------
    vec<ObserverConflict *>        observersConflict;          // Classes listen for conflict
    vec<ObserverNewDecision *>     observersNewDecision;       // Classes listen for decisions
    vec<ObserverDeleteDecision *>  observersDeleteDecision;    // Classes listen for decisions
    vec<ObserverDomainReduction *> observersDomainReduction;   // Classes listen for domain reduction

    //  -- Nogoods from Restarts  ---------------------------------------------------------------
    NoGoodsEngine *noGoodsEngine;
    bool           nogoodsFromRestarts = false;
    void           addNoGoodsFromRestarts();

    // --------------------------------------------------------------------------------------
    // Construction and initialisation
    // --------------------------------------------------------------------------------------

    explicit Solver(Problem &p);
    void addLastConflictReasoning(int value = -1);
    void addRandomizationFirstDescent();
    void addStickingValue();


    // --------------------------------------------------------------------------------------
    // Main methods
    // --------------------------------------------------------------------------------------

    RESULT firstCall() override;
    RESULT search() override;                     // The main function
    bool   manageSolution(int &backtrackLevel);   // Return true if the search is finished.

    // --------------------------------------------------------------------------------------
    // Decision methods
    // --------------------------------------------------------------------------------------
    void      newDecision(Variable *x, int idv);   // Assign a variable
    Variable *decisionVariableAtLevel(int lvl);    // Return the decision variable
    int       decisionLevel() const;               // Return the decision level
    bool      isAssigned(Variable *x) const;       // Return true if x is assigned


    // --------------------------------------------------------------------------------------
    // Backtrack methods
    // --------------------------------------------------------------------------------------

    void doRestart();
    void backtrack(bool isFull = false);        // Backtrack to previous level
    void backtrack(int level);                  // Backtrack to a given level
    void fullBacktrack(bool all = false);       // Backtrack to the root, if all=true remove everything (including root AC)
    void handleFailure(Variable *x, int idv);   // manage backtrack until fix point
    void handleFailure(int level);              // Manage backtrack to  this level (at least)
    void reinitializeConstraints();             // Force constraints to be propagated

    // --------------------------------------------------------------------------------------
    // Propagate methods
    // --------------------------------------------------------------------------------------

    void        addToQueue(Variable *x);                      // Add a variable to queue (side effect if used directly))
    Variable   *pickInQueue();                                // Pick a var in the prop queue
    Constraint *propagate(bool startWithSATEngine = false);   // Propagate the Queue
    bool        filterConstraint(Constraint *c, Variable *x);
    Constraint *propagateComplete();   // fill the queue and propagate everything

    bool entail(Constraint *c) {
        entailedConstraints.add(c->idc, decisionLevel());
        return true;   //
    }
    bool isEntailed(Constraint *c) const { return entailedConstraints.contains(c->idc); }
    // --------------------------------------------------------------------------------------
    // Domain variable modifications (add/remove values)
    // --------------------------------------------------------------------------------------

    bool delVal(Variable *x, int v);     // Use it to delete variable values
    bool delIdv(Variable *x, int idv);   // Use it to delete variable values.

    bool assignToVal(Variable *x, int v);     // Use it to assign variable value
    bool assignToIdv(Variable *x, int idv);   // Use it to assign variable value


    // --------------------------------------------------------------------------------------
    // Multiple values removal
    // --------------------------------------------------------------------------------------

    bool delValuesGE(Variable *x, int v);
    bool delValuesLE(Variable *x, int v);
    bool delValuesInDomain(Variable *x, Domain &d);
    bool delValuesNotInDomain(Variable *x, Domain &d);
    bool changeDomain(Variable *x, SparseSet &newIdvalues);
    bool delValuesInRange(Variable *x, int min, int max);    // del values from min to max excluded
    bool enforceLE(Variable *x, Variable *y, int k);         // x + k <= y
    bool enforceLE(Variable *x, Variable *y, Variable *z);   // x + y <= z
    bool enforceEQ(Variable *x, Variable *y, int k);         // X = Y + k
    bool enforceAddEQ(Variable *x, Variable *y, int k);      // X + Y = k
    bool enforceAddLE(Variable *x, Variable *y, int k);      // X + Y <= k
    bool enforceAddGE(Variable *x, Variable *y, int k);      // X + Y >= k
    // --------------------------------------------------------------------------------------
    // Observers methods
    // --------------------------------------------------------------------------------------

    void addObserverConflict(ObserverConflict *oc);   // oc wants to know when a conflict is reached
    void notifyConflict(Constraint *c);               // Notify classes that a conflict is reached

    void addObserverNewDecision(ObserverNewDecision *od);         // od wants to know when a decision is added or deleted
    void notifyNewDecision(Variable *x);                          // Notify classes that x is a new decision
    void addObserverDeleteDecision(ObserverDeleteDecision *od);   // od wants to know when a decision is added or deleted
    void notifyDeleteDecision(Variable *x, int v, bool isFull);   // Notify classes that x=v is not a decision,
    void notifyFullBactrack();                                    // Notify classes that we remove all facts

    void addObserverDomainReduction(ObserverDomainReduction *odr);
    void notifyDomainReduction(Variable *x, int idv);    //
    void notifyDomainAssignment(Variable *x, int idv);   //

    // --------------------------------------------------------------------------------------
    // minor methods
    // --------------------------------------------------------------------------------------

    void displayCurrentSolution(int verbosity) override;
    void printFinalStats() override;   // The final stats to print

    void displayHeaderCurrentSearchSpace();
    void displayCurrentSearchSpace();

    uint64_t globalTimestamps() const { return conflicts + decisions + nodes; }
    void     updateStatisticsWithNewConflict();
    bool     hasASolution() { return lastSolution.size() > 0; }
    void     displayTrail();

    void interrupt();   // Trigger a (potentially asynchronous) interruption of the solver.

    void setDecisionVariables(vec<Variable *> &vars);   // Set the decision variables
};


};   // namespace Cosoco

#endif /* SOLVER_H */
