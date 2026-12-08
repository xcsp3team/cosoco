#ifndef DOMAIN_H
#define DOMAIN_H


#include "mtl/LinkedSet.h"
#include "mtl/LinkedSetIterator.h"
#include "mtl/Vec.h"
#include "utils/Verbose.h"

namespace Cosoco {

class Domain : public LinkedSet {
    friend class Variable;

    friend class Solver;

   public:
    virtual ~Domain() = default;
    vec<int> nAssignments;
    using iterator         = LinkedSetIterator;
    using reverse_iterator = LinkedSetIterator;

    // ---------- Constructors and initialisation
    explicit Domain(int sz) : LinkedSet(sz, true) { }
    void reinitialize() { fill(); }

    // ---------- Virtual Method conversion id to value
    virtual int toIdv(int v)   = 0;
    virtual int toVal(int idv) = 0;

    // ---------- Methods related to deletion of values
    void delIdv(int idv, int level) { del(idv, level); }
    void delVal(int v, int level) { del(toIdv(v), level); }

    // ---------- Questions related to domain
    bool isIdentical(Domain &d) {
        if(maxSize() != d.maxSize())
            return false;
        for(int i = 0; i < maxSize(); i++)
            if(d.containsValue(toVal((*this)[i])) == false)
                return false;
        return true;
    }

    bool         isConnex() { return maximum() - minimum() + 1 == size(); }
    bool         isBoolean() { return maxSize() == 2 && minimum() == 0 && maximum() == 1; }
    virtual bool isIndexesAreValues() { return false; }


    // ---------- Method related to values
    bool isUniqueValue(int v) { return size() == 1 && containsValue(v); }

    bool containsValue(int v) {
        int idv = toIdv(v);
        return idv == -1 ? false : contains(idv);
    }

    bool containsIdv(int idv) { return contains(idv); }

    int minimum() {
        assert(size() > 0);
        return toVal(first());
    }

    int maximum() {
        assert(size() > 0);
        return toVal(last());
    }

    int firstId() { return first(); }
    int lastId() { return last(); }


    void restore(int level) { restoreLimit(level); }

    // Display
    virtual void display() {
        printf("{");
        for(int idv = first(); idv != -1; idv = next(idv)) printf("%d ", toVal(idv));
    }

    virtual size_t hash() = 0;

    virtual bool equals(Domain *d) = 0;
};

}   // namespace Cosoco

#endif
