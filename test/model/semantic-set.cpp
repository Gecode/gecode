/*
 *  Main authors:
 *     The Gecode team
 *
 *  Copyright:
 *     The Gecode team, 2026
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment.
 *
 *  Permission is hereby granted, free of charge, to any person obtaining
 *  a copy of this software and associated documentation files (the
 *  "Software"), to deal in the Software without restriction, including
 *  without limitation the rights to use, copy, modify, merge, publish,
 *  distribute, sublicense, and/or sell copies of the Software, and to
 *  permit persons to whom the Software is furnished to do so, subject to
 *  the following conditions:
 *
 *  The above copyright notice and this permission notice shall be
 *  included in all copies or substantial portions of the Software.
 *
 *  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 *  EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 *  MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 *  NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
 *  LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
 *  OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
 *  WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

#include "test/model/semantic.hh"

#ifdef GECODE_HAS_SET_VARS

#include <gecode/minimodel.hh>
#include <gecode/model/flatzinc.hh>

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace Test::Model::Semantic { namespace {

    using namespace Gecode;
    using IntExprs = Gecode::Model::IntExprArgs;
    using SetExprs = Gecode::Model::SetExprArgs;
    using OptionalSets = Gecode::Model::OptionalSetExprArgs;
    /// The elements of a set in increasing order
    using Elements = std::vector<int>;

    /// Return the shape of \a count sets over [\a min,\a max] beside \a ints integers over [\a imin,\a imax]
    Shape
    set_shape(int count, int min, int max, int ints = 0, int imin = 0, int imax = 0, int bools = 0,
              Reification reification = Reification::None) {
        return {ints, imin, imax, bools, reification, {count, min, max}};
    }

    /// Return the set relations
    std::vector<SetRelType>
    all_set_relations() {
        return {SRT_EQ, SRT_NQ, SRT_SUB, SRT_SUP, SRT_DISJOINT, SRT_COMPLEMENT, SRT_LQ, SRT_LT, SRT_GQ, SRT_GR};
    }

    /// Return the name of \a srt without its SRT_ prefix, for test names
    std::string
    set_relation_name(SetRelType srt) {
        static const char* const names[] = {"EQ", "NQ", "SUB", "SUP", "DISJOINT", "COMPLEMENT", "LQ", "LT", "GQ", "GR"};
        return names[std::to_underlying(srt)];
    }

    /// Return the name of \a sot without its SOT_ prefix, for test names
    std::string
    set_operation_name(SetOpType sot) {
        static const char* const names[] = {"UNION", "DISJOINT_UNION", "INTERSECTION", "MINUS"};
        return names[std::to_underlying(sot)];
    }

    bool
    contains(const Elements& s, int v) {
        return std::ranges::binary_search(s, v);
    }

    bool
    subset(const Elements& x, const Elements& y) {
        return std::ranges::includes(y, x);
    }

    Elements
    intersection(const Elements& x, const Elements& y) {
        Elements z;
        std::ranges::set_intersection(x, y, std::back_inserter(z));
        return z;
    }

    Elements
    union_of(const Elements& x, const Elements& y) {
        Elements z;
        std::ranges::set_union(x, y, std::back_inserter(z));
        return z;
    }

    Elements
    difference(const Elements& x, const Elements& y) {
        Elements z;
        std::ranges::set_difference(x, y, std::back_inserter(z));
        return z;
    }

    Elements
    symmetric_difference(const Elements& x, const Elements& y) {
        Elements z;
        std::ranges::set_symmetric_difference(x, y, std::back_inserter(z));
        return z;
    }

    /**
     * Whether \a x <= \a y in the native set order: the sets are equal, or
     * the least element in exactly one of them belongs to \a y
     */
    bool
    set_lq(const Elements& x, const Elements& y) {
        const Elements d = symmetric_difference(x, y);
        return d.empty() || contains(y, d.front());
    }

    /// Whether \a x \a srt \a y holds; complements never hold in a small universe
    bool
    set_holds(const Elements& x, SetRelType srt, const Elements& y) {
        switch (srt) {
        case SRT_EQ:
            return x == y;
        case SRT_NQ:
            return x != y;
        case SRT_SUB:
            return subset(x, y);
        case SRT_SUP:
            return subset(y, x);
        case SRT_DISJOINT:
            return intersection(x, y).empty();
        case SRT_COMPLEMENT:
            return false;
        case SRT_LQ:
            return set_lq(x, y);
        case SRT_LT:
            return x != y && set_lq(x, y);
        case SRT_GQ:
            return set_lq(y, x);
        case SRT_GR:
            return x != y && set_lq(y, x);
        }
        throw std::logic_error("unknown set relation");
    }

    /// Whether the sets \a sets[0..n-1] are pairwise in relation \a srt in order
    bool
    chained(const std::vector<Elements>& sets, SetRelType srt) {
        for (std::size_t i = 1; i < sets.size(); i++)
            if (!set_holds(sets[i - 1], srt, sets[i]))
                return false;
        return true;
    }

    /// Whether \a x is lexicographically \a srt \a y (SRT_LT, SRT_LQ, SRT_GR, SRT_GQ)
    bool
    lex_holds(const std::vector<Elements>& x, SetRelType srt, const std::vector<Elements>& y) {
        if (srt == SRT_GR)
            return lex_holds(y, SRT_LT, x);
        if (srt == SRT_GQ)
            return lex_holds(y, SRT_LQ, x);
        for (std::size_t i = 0; i < x.size(); i++)
            if (x[i] != y[i])
                return set_lq(x[i], y[i]);
        return srt == SRT_LQ;
    }

    /// Return the sets a.sets[first..first+n-1]
    std::vector<Elements>
    sets_of(const Assignment& a, int first, int n) {
        return {a.sets.begin() + first, a.sets.begin() + first + n};
    }

    /// Return n optional sets: values from sets[first], presences from bools[0]
    OptionalSets
    optional_sets(const ModelVariables& v, int first, int n) {
        OptionalSets args(n);
        for (int i = 0; i < n; i++)
            args[i] = {v.sets[static_cast<std::size_t>(first) + static_cast<std::size_t>(i)],
                       v.bools[static_cast<std::size_t>(i)]};
        return args;
    }

    /// Return \a values as an IntSet
    IntSet
    as_int_set(const Elements& values) {
        return IntSet(IntArgs(values));
    }

    /// Whether some present set equals the last set
    bool
    optional_member_holds(const Assignment& a) {
        const std::size_t n = a.sets.size() - 1;
        for (std::size_t i = 0; i < n; i++)
            if (a.bools[i] == 1 && a.sets[i] == a.sets[n])
                return true;
        return false;
    }

    /**
     * Whether the present sets satisfy precedence of \a s over \a t: a set
     * holding \a t but not \a s follows one holding \a s but not \a t.
     */
    bool
    optional_precede_holds(const Assignment& a, int s, int t) {
        bool seen = false;
        for (std::size_t i = 0; i < a.sets.size(); i++) {
            if (a.bools[i] == 0)
                continue;
            const bool has_s = contains(a.sets[i], s), has_t = contains(a.sets[i], t);
            if (has_t && !has_s && !seen)
                return false;
            seen = seen || (has_s && !has_t);
        }
        return true;
    }

    /// The number of sets in a.sets[0..n-1] equal to \a value
    int
    occurrences(const Assignment& a, int n, const Elements& value) {
        return static_cast<int>(std::count(a.sets.begin(), a.sets.begin() + n, value));
    }

    /// The number of sets in a.sets that contain \a value
    int
    containing(const Assignment& a, int value) {
        return static_cast<int>(
            std::ranges::count_if(a.sets, [value](const Elements& s) { return contains(s, value); }));
    }

    /// Whether every set is a subset of \a cover
    bool
    covered(const Assignment& a, const Elements& cover) {
        return std::ranges::all_of(a.sets, [&cover](const Elements& s) { return subset(s, cover); });
    }

    /**
     * Probes for a relation of two sets over [1,3]: s0 holds 1 and s1 lies
     * in {1,2}, or s0 lies in {2} and s1 holds 2 and 3
     */
    Propagation
    set_pair_probes() {
        return {{{{}, {}, {{IntSet(1, 1), IntSet(1, 3)}, {IntSet::empty, IntSet(1, 2)}}},
                 {{}, {}, {{IntSet::empty, IntSet(2, 2)}, {IntSet(2, 3), IntSet(1, 3)}}}},
                {}};
    }

    /**
     * Probes for s0 op s1 relation s2 over [1,2]: s0 holds 1 and s2 lies in
     * {1}, or s0 holds 1 and s1 holds 2
     */
    Propagation
    set_operation_probes() {
        return {{{{}, {}, {{IntSet(1, 1), IntSet(1, 2)}, {IntSet::empty, IntSet(1, 2)}, {IntSet::empty, IntSet(1, 1)}}},
                 {{}, {}, {{IntSet(1, 1), IntSet(1, 2)}, {IntSet(2, 2), IntSet(1, 2)}}}},
                {}};
    }

    void
    create_relations() {
        for (SetRelType srt : all_set_relations()) {
            const std::string r = set_relation_name(srt);
            (void)new NativeTest(
                "Set::Rel::Variable::" + r, "rel(Model&,Model::SetExpr,SetRelType,Model::SetExpr)", set_shape(2, 1, 3),
                [srt](Gecode::Model& m, const ModelVariables& v, const Posting&) { rel(m, v.sets[0], srt, v.sets[1]); },
                [srt](Space& home, const NativeVariables& v, const Posting&) { rel(home, v.sets[0], srt, v.sets[1]); },
                default_level(), set_pair_probes());
            (void)new NativeTest(
                "Set::Rel::Variable::Reified::" + r,
                "rel(Model&,Model::SetExpr,SetRelType,Model::SetExpr,Model::Reify)",
                set_shape(2, 1, 2, 0, 0, 0, 0, Reification::Modes),
                [srt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, v.sets[0], srt, v.sets[1], v.reify(p.mode));
                },
                [srt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.sets[0], srt, v.sets[1], v.reify(p.mode));
                },
                default_level());
            (void)new NativeTest(
                "Set::Rel::Integer::" + r, "rel(Model&,Model::IntExpr,SetRelType,Model::SetExpr)",
                set_shape(1, 1, 3, 1, 0, 3),
                [srt](Gecode::Model& m, const ModelVariables& v, const Posting&) { rel(m, v.ints[0], srt, v.sets[0]); },
                [srt](Space& home, const NativeVariables& v, const Posting&) { rel(home, v.ints[0], srt, v.sets[0]); },
                default_level());
            (void)new NativeTest(
                "Set::Rel::Integer::Reified::" + r, "rel(Model&,Model::IntExpr,SetRelType,Model::SetExpr,Model::Reify)",
                set_shape(1, 1, 2, 1, 0, 2, 0, Reification::Modes),
                [srt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, v.ints[0], srt, v.sets[0], v.reify(p.mode));
                },
                [srt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.ints[0], srt, v.sets[0], v.reify(p.mode));
                },
                default_level());
            (void)new NativeTest(
                "Set::Rel::Integer::Constant::" + r, "rel(Model&,Model::IntExpr,SetRelType,Model::SetExpr)",
                set_shape(1, 1, 3),
                [srt](Gecode::Model& m, const ModelVariables& v, const Posting&) { rel(m, 2, srt, v.sets[0]); },
                [srt](Space& home, const NativeVariables& v, const Posting&) {
                    rel(home, IntVar(home, 2, 2), srt, v.sets[0]);
                },
                default_level());
            for (SetOpType sot : {SOT_UNION, SOT_DISJOINT_UNION, SOT_INTERSECTION, SOT_MINUS})
                (void)new NativeTest(
                    "Set::Rel::Operation::" + set_operation_name(sot) + "::" + r,
                    "rel(Model&,Model::SetExpr,SetOpType,Model::SetExpr,SetRelType,Model::SetExpr)", set_shape(3, 1, 2),
                    [sot, srt](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                        rel(m, v.sets[0], sot, v.sets[1], srt, v.sets[2]);
                    },
                    [sot, srt](Space& home, const NativeVariables& v, const Posting&) {
                        rel(home, v.sets[0], sot, v.sets[1], srt, v.sets[2]);
                    },
                    default_level(), set_operation_probes());
        }
        for (SetOpType sot : {SOT_UNION, SOT_DISJOINT_UNION, SOT_INTERSECTION})
            (void)new NativeTest(
                "Set::Rel::Array::" + set_operation_name(sot),
                "rel(Model&,SetOpType,const Model::SetExprArgs&,Model::SetExpr)", set_shape(4, 1, 2),
                [sot](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    rel(m, sot, v.set_args(0, 3), v.sets[3]);
                },
                [sot](Space& home, const NativeVariables& v, const Posting&) {
                    rel(home, sot, v.set_args(0, 3), v.sets[3]);
                },
                default_level());
        for (SetOpType sot : {SOT_UNION, SOT_DISJOINT_UNION, SOT_INTERSECTION})
            (void)new NativeTest(
                "Set::Rel::Array::Constant::" + set_operation_name(sot),
                "rel(Model&,SetOpType,const Model::SetExprArgs&,Model::SetExpr)", set_shape(2, 1, 3),
                [sot](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    rel(m, sot, v.set_args(0, 2), IntSet(1, 2));
                },
                [sot](Space& home, const NativeVariables& v, const Posting&) {
                    rel(home, sot, v.set_args(0, 2), SetVar(home, IntSet(1, 2), IntSet(1, 2)));
                },
                default_level());
        for (SetRelType srt : {SRT_EQ, SRT_LQ, SRT_GQ})
            (void)new PredicateTest(
                "Set::Rel::Order::" + set_relation_name(srt), "rel(Model&,const Model::SetExprArgs&,SetRelType)",
                set_shape(3, 1, 2),
                [srt](Gecode::Model& m, const ModelVariables& v, const Posting&) { rel(m, v.set_args(0, 3), srt); },
                [srt](const Assignment& a) { return chained(a.sets, srt); }, default_level());
        for (SetRelType srt : {SRT_LT, SRT_LQ, SRT_GR, SRT_GQ})
            (void)new PredicateTest(
                "Set::Rel::Lex::" + set_relation_name(srt),
                "rel(Model&,const Model::SetExprArgs&,SetRelType,const Model::SetExprArgs&)", set_shape(4, 1, 2),
                [srt](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    rel(m, v.set_args(0, 2), srt, v.set_args(2, 2));
                },
                [srt](const Assignment& a) { return lex_holds(sets_of(a, 0, 2), srt, sets_of(a, 2, 2)); },
                default_level());
    }

    /// Whether (x0 & x1) == x2
    bool
    composed_holds(const Assignment& a) {
        return intersection(a.sets[0], a.sets[1]) == a.sets[2];
    }

    /// Whether (x0 - x1) is disjoint from x2
    bool
    composed_disjoint_holds(const Assignment& a) {
        return intersection(difference(a.sets[0], a.sets[1]), a.sets[2]).empty();
    }

    /// Whether (x0 | x1) <= x2
    bool
    composed_subset_holds(const Assignment& a) {
        return subset(union_of(a.sets[0], a.sets[1]), a.sets[2]);
    }

    void
    create_expressions() {
        const Shape three = set_shape(3, 1, 2);
        const Shape reified_three = set_shape(3, 1, 2, 0, 0, 0, 0, Reification::Modes);
        (void)new NativeTest(
            "Set::Expr::Relation::NQ", "rel(Model&,const Model::SetRelation&,const ModelExprPropLevels&)",
            set_shape(2, 1, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, Gecode::Model::SetExpr(v.sets[0]) != v.sets[1], ModelExprPropLevels(p.ipl));
            },
            [](Space& home, const NativeVariables& v, const Posting&) { rel(home, v.sets[0], SRT_NQ, v.sets[1]); },
            default_level());
        (void)new PredicateTest(
            "Set::Expr::Relation::Composed", "rel(Model&,const Model::SetRelation&,const ModelExprPropLevels&)", three,
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, (Gecode::Model::SetExpr(v.sets[0]) & v.sets[1]) == v.sets[2], ModelExprPropLevels(p.ipl));
            },
            composed_holds, default_level());
        (void)new PredicateTest(
            "Set::Expr::Relation::Composed::Reified",
            "rel(Model&,const Model::SetRelation&,Model::Reify,const ModelExprPropLevels&)", reified_three,
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, (Gecode::Model::SetExpr(v.sets[0]) - v.sets[1]) || v.sets[2], v.reify(p.mode),
                    ModelExprPropLevels(p.ipl));
            },
            composed_disjoint_holds, default_level());
        (void)new NativeTest(
            "Set::Expr::Relation::Reified::EQ",
            "rel(Model&,const Model::SetRelation&,Model::Reify,const ModelExprPropLevels&)",
            set_shape(2, 1, 2, 0, 0, 0, 0, Reification::Modes),
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, Gecode::Model::SetExpr(v.sets[0]) == v.sets[1], v.reify(p.mode), ModelExprPropLevels(p.ipl));
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                rel(home, v.sets[0], SRT_EQ, v.sets[1], v.reify(p.mode));
            },
            default_level());
        (void)new NativeTest(
            "Set::Expr::Comparison::SUP", "rel(Model&,const Model::SetComparison&,const ModelExprPropLevels&)",
            set_shape(2, 1, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, Gecode::Model::SetExpr(v.sets[0]) >= v.sets[1], ModelExprPropLevels(p.ipl));
            },
            [](Space& home, const NativeVariables& v, const Posting&) { rel(home, v.sets[0], SRT_SUP, v.sets[1]); },
            default_level());
        (void)new PredicateTest(
            "Set::Expr::Comparison::Composed", "rel(Model&,const Model::SetComparison&,const ModelExprPropLevels&)",
            three,
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, (Gecode::Model::SetExpr(v.sets[0]) | v.sets[1]) <= v.sets[2], ModelExprPropLevels(p.ipl));
            },
            composed_subset_holds, default_level());
        (void)new PredicateTest(
            "Set::Expr::Comparison::Composed::Reified",
            "rel(Model&,const Model::SetComparison&,Model::Reify,const ModelExprPropLevels&)", reified_three,
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, (Gecode::Model::SetExpr(v.sets[0]) | v.sets[1]) <= v.sets[2], v.reify(p.mode),
                    ModelExprPropLevels(p.ipl));
            },
            composed_subset_holds, default_level());
    }

    void
    create_integer_views() {
        (void)new NativeTest(
            "Set::Cardinality", "cardinality(Model&,Model::SetExpr,Model::IntExpr)", set_shape(1, 1, 3, 1, 0, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { cardinality(m, v.sets[0], v.ints[0]); },
            [](Space& home, const NativeVariables& v, const Posting&) { cardinality(home, v.sets[0], v.ints[0]); },
            default_level(),
            {{{{}, {}, {{IntSet(1, 2), IntSet(1, 3)}}},
              {{IntSet(0, 0)}},
              {{IntSet({1, 3})}, {}, {{IntSet(1, 1), IntSet(1, 2)}}}},
             {}});
        (void)new NativeTest(
            "Set::Min", "min(Model&,Model::SetExpr,Model::IntExpr)", set_shape(1, 1, 3, 1, 0, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { min(m, v.sets[0], v.ints[0]); },
            [](Space& home, const NativeVariables& v, const Posting&) { min(home, v.sets[0], v.ints[0]); },
            default_level());
        (void)new NativeTest(
            "Set::Min::Reified", "min(Model&,Model::SetExpr,Model::IntExpr,Model::Reify)",
            set_shape(1, 1, 3, 1, 0, 3, 0, Reification::Modes),
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                min(m, v.sets[0], v.ints[0], v.reify(p.mode));
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                min(home, v.sets[0], v.ints[0], v.reify(p.mode));
            },
            default_level());
        (void)new NativeTest(
            "Set::Max", "max(Model&,Model::SetExpr,Model::IntExpr)", set_shape(1, 1, 3, 1, 0, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { max(m, v.sets[0], v.ints[0]); },
            [](Space& home, const NativeVariables& v, const Posting&) { max(home, v.sets[0], v.ints[0]); },
            default_level());
        (void)new NativeTest(
            "Set::Max::Reified", "max(Model&,Model::SetExpr,Model::IntExpr,Model::Reify)",
            set_shape(1, 1, 3, 1, 0, 3, 0, Reification::Modes),
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                max(m, v.sets[0], v.ints[0], v.reify(p.mode));
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                max(home, v.sets[0], v.ints[0], v.reify(p.mode));
            },
            default_level());
        const IntArgs elements{1, 2, 3}, weights{2, -1, 3};
        (void)new NativeTest(
            "Set::Weights", "weights(Model&,const IntArgs&,const IntArgs&,Model::SetExpr,Model::IntExpr)",
            set_shape(1, 1, 3, 1, -1, 4),
            [elements, weights](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                Gecode::weights(m, elements, weights, v.sets[0], v.ints[0]);
            },
            [elements, weights](Space& home, const NativeVariables& v, const Posting&) {
                Gecode::weights(home, elements, weights, v.sets[0], v.ints[0]);
            },
            default_level());
        (void)new NativeTest(
            "Set::Ite", "ite(Model&,Model::BoolExpr,Model::SetExpr,Model::SetExpr,Model::SetExpr)",
            set_shape(3, 1, 2, 0, 0, 0, 1),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                ite(m, v.bools[0], v.sets[0], v.sets[1], v.sets[2]);
            },
            [](Space& home, const NativeVariables& v, const Posting&) {
                ite(home, v.bools[0], v.sets[0], v.sets[1], v.sets[2]);
            },
            default_level());
        (void)new PredicateTest(
            "Set::SymmetricDifference", "set_symmetric_difference(Model&,Model::SetExpr,Model::SetExpr,Model::SetExpr)",
            set_shape(3, 1, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                set_symmetric_difference(m, v.sets[0], v.sets[1], v.sets[2]);
            },
            [](const Assignment& a) { return symmetric_difference(a.sets[0], a.sets[1]) == a.sets[2]; },
            default_level());
    }

    void
    create_structure() {
        (void)new NativeTest(
            "Set::Convex", "convex(Model&,Model::SetExpr)", set_shape(1, 1, 4),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { convex(m, v.sets[0]); },
            [](Space& home, const NativeVariables& v, const Posting&) { convex(home, v.sets[0]); }, default_level());
        (void)new NativeTest(
            "Set::Convex::Hull", "convex(Model&,Model::SetExpr,Model::SetExpr)", set_shape(2, 1, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { convex(m, v.sets[0], v.sets[1]); },
            [](Space& home, const NativeVariables& v, const Posting&) { convex(home, v.sets[0], v.sets[1]); },
            default_level());
        (void)new NativeTest(
            "Set::Sequence", "sequence(Model&,const Model::SetExprArgs&)", set_shape(3, 1, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { sequence(m, v.set_args(0, 3)); },
            [](Space& home, const NativeVariables& v, const Posting&) { sequence(home, v.sets); }, default_level());
        (void)new NativeTest(
            "Set::Sequence::Union", "sequence(Model&,const Model::SetExprArgs&,Model::SetExpr)", set_shape(3, 1, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { sequence(m, v.set_args(0, 2), v.sets[2]); },
            [](Space& home, const NativeVariables& v, const Posting&) { sequence(home, v.set_args(0, 2), v.sets[2]); },
            default_level());
        (void)new NativeTest(
            "Set::AtmostOne", "atmost_one(Model&,const Model::SetExprArgs&,unsigned int)", set_shape(3, 1, 4),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { atmost_one(m, v.set_args(0, 3), 2); },
            [](Space& home, const NativeVariables& v, const Posting&) { atmost_one(home, v.sets, 2); },
            default_level());
        (void)new NativeTest(
            "Set::AtmostOne::Single", "atmost_one(Model&,const Model::SetExprArgs&,unsigned int)", set_shape(2, 1, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { atmost_one(m, v.set_args(0, 2), 1); },
            [](Space& home, const NativeVariables& v, const Posting&) { cardinality(home, v.sets, 1, 1); },
            default_level());
        (void)new PredicateTest(
            "Set::Distinct", "distinct(Model&,const Model::SetExprArgs&)", set_shape(3, 1, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { distinct(m, v.set_args(0, 3)); },
            [](const Assignment& a) {
                return a.sets[0] != a.sets[1] && a.sets[0] != a.sets[2] && a.sets[1] != a.sets[2];
            },
            default_level());
        (void)new PredicateTest(
            "Set::Disjoint", "disjoint(Model&,const Model::SetExprArgs&)", set_shape(3, 1, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { disjoint(m, v.set_args(0, 3)); },
            [](const Assignment& a) {
                return intersection(a.sets[0], a.sets[1]).empty() && intersection(a.sets[0], a.sets[2]).empty() &&
                       intersection(a.sets[1], a.sets[2]).empty();
            },
            default_level());
    }

    void
    create_counting() {
        const Elements literal{1};
        for (IntRelType irt : all_relations()) {
            const std::string r = relation_name(irt);
            (void)new PredicateTest(
                "Set::Count::Variable::" + r,
                "count(Model&,const Model::SetExprArgs&,const Model::SetExpr&,IntRelType,Model::IntExpr,IntPropLevel)",
                set_shape(3, 1, 2, 1, 0, 2),
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    count(m, v.set_args(0, 2), v.sets[2], irt, v.ints[0], p.ipl);
                },
                [irt](const Assignment& a) { return holds(occurrences(a, 2, a.sets[2]), irt, a.ints[0]); },
                default_level());
            (void)new PredicateTest(
                "Set::Count::Variable::Reified::" + r,
                "count(Model&,const Model::SetExprArgs&,const Model::SetExpr&,IntRelType,Model::IntExpr,Model::Reify,"
                "IntPropLevel)",
                set_shape(3, 1, 2, 1, 0, 2, 0, Reification::Modes),
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    count(m, v.set_args(0, 2), v.sets[2], irt, v.ints[0], v.reify(p.mode), p.ipl);
                },
                [irt](const Assignment& a) { return holds(occurrences(a, 2, a.sets[2]), irt, a.ints[0]); },
                default_level());
            (void)new PredicateTest(
                "Set::Count::Constant::" + r,
                "count(Model&,const Model::SetExprArgs&,const IntSet&,IntRelType,int,IntPropLevel)", set_shape(3, 1, 2),
                [irt, literal](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    count(m, v.set_args(0, 3), as_int_set(literal), irt, 1, p.ipl);
                },
                [irt, literal](const Assignment& a) { return holds(occurrences(a, 3, literal), irt, 1); },
                default_level());
            (void)new PredicateTest(
                "Set::Count::Constant::Reified::" + r,
                "count(Model&,const Model::SetExprArgs&,const IntSet&,IntRelType,int,Model::Reify,IntPropLevel)",
                set_shape(2, 1, 2, 0, 0, 0, 0, Reification::Modes),
                [irt, literal](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    count(m, v.set_args(0, 2), as_int_set(literal), irt, 1, v.reify(p.mode), p.ipl);
                },
                [irt, literal](const Assignment& a) { return holds(occurrences(a, 2, literal), irt, 1); },
                default_level());
        }
        const IntArgs cover{1, 3};
        const Elements cover_elements{1, 3};
        for (bool closed : {false, true}) {
            const std::string c = closed ? "::Closed" : "";
            (void)new PredicateTest(
                "Set::GlobalCardinality" + c,
                "global_cardinality(Model&,const Model::SetExprArgs&,const IntArgs&,const Model::IntExprArgs&,bool,"
                "IntPropLevel)",
                set_shape(2, 1, 3, 2, 0, 2),
                [cover, closed](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    global_cardinality(m, v.set_args(0, 2), cover, IntExprs(v.ints), closed, p.ipl);
                },
                [closed, cover_elements](const Assignment& a) {
                    return containing(a, 1) == a.ints[0] && containing(a, 3) == a.ints[1] &&
                           (!closed || covered(a, cover_elements));
                },
                default_level());
            (void)new PredicateTest(
                "Set::GlobalCardinality::Bounds" + c,
                "global_cardinality(Model&,const Model::SetExprArgs&,const IntArgs&,const IntArgs&,const IntArgs&,bool,"
                "IntPropLevel)",
                set_shape(2, 1, 3),
                [cover, closed](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    global_cardinality(m, v.set_args(0, 2), cover, IntArgs{0, 1}, IntArgs{1, 2}, closed, p.ipl);
                },
                [closed, cover_elements](const Assignment& a) {
                    return containing(a, 1) <= 1 && containing(a, 3) >= 1 && (!closed || covered(a, cover_elements));
                },
                default_level());
        }
        const std::vector<IntSet> sets{IntSet({0, 1}), IntSet({2}), IntSet::empty, IntSet({0, 2})};
        const std::vector<int> sums{1, 3, 0, 5};
        (void)new PredicateTest(
            "Set::SumPred",
            "sum_pred(Model&,const Model::IntExpr&,const IntSetArgs&,const IntArgs&,const Model::IntExpr&)",
            {2, 0, 4, 0},
            [sets](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                sum_pred(m, v.ints[0], sets, IntArgs{2, -1, 3}, v.ints[1]);
            },
            [sums](const Assignment& a) {
                return std::cmp_less(a.ints[0], sums.size()) && sums[static_cast<std::size_t>(a.ints[0])] == a.ints[1];
            },
            default_level());
    }

    void
    create_members() {
        (void)new PredicateTest(
            "Set::Member", "member(Model&,const Model::SetExprArgs&,Model::SetExpr)", set_shape(3, 1, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { member(m, v.set_args(0, 2), v.sets[2]); },
            [](const Assignment& a) { return a.sets[0] == a.sets[2] || a.sets[1] == a.sets[2]; }, default_level());
        (void)new PredicateTest(
            "Set::Member::Optional", "member(Model&,const Model::OptionalSetExprArgs&,Model::SetExpr)",
            set_shape(3, 1, 2, 0, 0, 0, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                member(m, optional_sets(v, 0, 2), v.sets[2]);
            },
            optional_member_holds, default_level());
        (void)new NativeTest(
            "Set::Precede", "precede(Model&,const Model::SetExprArgs&,int,int)", set_shape(3, 1, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { precede(m, v.set_args(0, 3), 1, 2); },
            [](Space& home, const NativeVariables& v, const Posting&) { precede(home, v.sets, 1, 2); },
            default_level());
        (void)new NativeTest(
            "Set::Precede::Chain", "precede(Model&,const Model::SetExprArgs&,const IntArgs&)", set_shape(3, 1, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                precede(m, v.set_args(0, 3), IntArgs{1, 2, 3});
            },
            [](Space& home, const NativeVariables& v, const Posting&) { precede(home, v.sets, IntArgs{1, 2, 3}); },
            default_level());
        (void)new PredicateTest(
            "Set::Precede::Optional", "precede(Model&,const Model::OptionalSetExprArgs&,int,int)",
            set_shape(3, 1, 2, 0, 0, 0, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { precede(m, optional_sets(v, 0, 3), 1, 2); },
            [](const Assignment& a) { return optional_precede_holds(a, 1, 2); }, default_level());
        (void)new PredicateTest(
            "Set::Precede::Optional::Chain", "precede(Model&,const Model::OptionalSetExprArgs&,const IntArgs&)",
            set_shape(2, 1, 3, 0, 0, 0, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                precede(m, optional_sets(v, 0, 2), IntArgs{1, 2, 3});
            },
            [](const Assignment& a) { return optional_precede_holds(a, 1, 2) && optional_precede_holds(a, 2, 3); },
            default_level());
    }

    /// Return the native index \a index - \a offset
    IntVar
    shifted(Space& home, IntVar index, int offset) {
        return expr(home, index - offset);
    }

    void
    create_elements() {
        const std::vector<IntSet> constants{IntSet({1}), IntSet({1, 2}), IntSet::empty};
        const IntSetArgs native_constants(constants.begin(), constants.end());
        (void)new NativeTest(
            "Set::Element::Variable", "element(Model&,const Model::SetExprArgs&,Model::IntExpr,int,Model::SetExpr)",
            set_shape(3, 1, 2, 1, 0, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                element(m, v.set_args(0, 2), v.ints[0], 1, v.sets[2]);
            },
            [](Space& home, const NativeVariables& v, const Posting&) {
                element(home, v.set_args(0, 2), shifted(home, v.ints[0], 1), v.sets[2]);
            },
            default_level());
        (void)new NativeTest(
            "Set::Element::Constant", "element(Model&,const IntSetArgs&,Model::IntExpr,int,Model::SetExpr)",
            set_shape(1, 1, 2, 1, -1, 3),
            [constants](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                element(m, constants, v.ints[0], 0, v.sets[0]);
            },
            [native_constants](Space& home, const NativeVariables& v, const Posting&) {
                element(home, native_constants, v.ints[0], v.sets[0]);
            },
            default_level());
        (void)new NativeTest(
            "Set::Element::Matrix::Variable",
            "element(Model&,const Model::SetExprArgs&,Model::IntExpr,int,std::uint32_t,Model::IntExpr,int,"
            "std::uint32_t,Model::SetExpr)",
            set_shape(5, 1, 2, 2, 0, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                element(m, v.set_args(0, 4), v.ints[0], 1, 2, v.ints[1], 0, 2, v.sets[4]);
            },
            [](Space& home, const NativeVariables& v, const Posting&) {
                element(home, v.set_args(0, 4), shifted(home, v.ints[0], 1), 2, v.ints[1], 2, v.sets[4]);
            },
            default_level());
        const std::vector<IntSet> matrix{IntSet({1}), IntSet::empty, IntSet({1, 2}),
                                         IntSet({2}), IntSet({1}),   IntSet({2})};
        const IntSetArgs native_matrix(matrix.begin(), matrix.end());
        (void)new NativeTest(
            "Set::Element::Matrix::Constant",
            "element(Model&,const IntSetArgs&,Model::IntExpr,int,std::uint32_t,Model::IntExpr,int,"
            "std::uint32_t,Model::SetExpr)",
            set_shape(1, 1, 2, 2, 0, 3),
            [matrix](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                element(m, matrix, v.ints[0], 0, 3, v.ints[1], 1, 2, v.sets[0]);
            },
            [native_matrix](Space& home, const NativeVariables& v, const Posting&) {
                element(home, native_matrix, v.ints[0], 3, shifted(home, v.ints[1], 1), 2, v.sets[0]);
            },
            default_level());
        const IntSet universe(1, 3);
        for (SetOpType sot : {SOT_UNION, SOT_INTERSECTION, SOT_DISJOINT_UNION}) {
            (void)new NativeTest(
                "Set::Element::Operation::Variable::" + set_operation_name(sot),
                "element(Model&,SetOpType,const Model::SetExprArgs&,Model::SetExpr,Model::SetExpr,const IntSet&)",
                set_shape(4, 0, 1),
                [sot, universe](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    element(m, sot, v.set_args(0, 2), v.sets[2], v.sets[3], universe);
                },
                [sot, universe](Space& home, const NativeVariables& v, const Posting&) {
                    element(home, sot, v.set_args(0, 2), v.sets[2], v.sets[3], universe);
                },
                default_level());
            (void)new NativeTest(
                "Set::Element::Operation::Constant::" + set_operation_name(sot),
                "element(Model&,SetOpType,const IntSetArgs&,Model::SetExpr,Model::SetExpr,const IntSet&)",
                set_shape(2, 0, 2),
                [sot, constants, universe](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    element(m, sot, constants, v.sets[0], v.sets[1], universe);
                },
                [sot, native_constants, universe](Space& home, const NativeVariables& v, const Posting&) {
                    element(home, sot, native_constants, v.sets[0], v.sets[1], universe);
                },
                default_level());
        }
    }

    /// Whether the last set holds exactly the integers indexed by the first
    bool
    range_holds(const Assignment& a) {
        Elements values;
        for (int i : a.sets[0])
            values.push_back(a.ints[static_cast<std::size_t>(i)]);
        std::ranges::sort(values);
        values.erase(std::ranges::unique(values).begin(), values.end());
        return values == a.sets[1];
    }

    /// The largest value of the sets of the roots test
    constexpr int roots_set_max = 2;

    /// Whether \a s holds exactly the indexes of integers in \a t, and, as in
    /// native roots, every integer lies in 0..\a set_max
    bool
    is_roots(const Assignment& a, const Elements& s, const Elements& t, int set_max = roots_set_max) {
        Elements indexes;
        for (std::size_t i = 0; i < a.ints.size(); i++) {
            if (a.ints[i] < 0 || a.ints[i] > set_max)
                return false;
            if (contains(t, a.ints[i]))
                indexes.push_back(static_cast<int>(i));
        }
        return indexes == s;
    }

    /// Whether the first set holds exactly the indexes of integers in the last
    bool
    roots_holds(const Assignment& a) {
        return is_roots(a, a.sets[0], a.sets[1]);
    }

    /// Whether the only set holds exactly the indexes of integers in itself
    bool
    roots_shared_holds(const Assignment& a) {
        return is_roots(a, a.sets[0], a.sets[0]);
    }

    /// Whether the first set holds exactly the indexes of integers in the last,
    /// for sets within {0}
    bool
    roots_single_holds(const Assignment& a) {
        return is_roots(a, a.sets[0], a.sets[1], 0);
    }

    void
    create_channels() {
        (void)new NativeTest(
            "Set::Channel::Integer", "channel(Model&,const Model::IntExprArgs&,const Model::SetExprArgs&,IntPropLevel)",
            set_shape(2, 0, 2, 3, 0, 1),
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                channel(m, IntExprs(v.ints), v.set_args(0, 2), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting&) { channel(home, v.ints, v.sets); },
            default_level(), {{{{IntSet(1, 1)}}, {{}, {}, {{IntSet::empty, IntSet(1, 2)}}}}, {}});
        (void)new NativeTest(
            "Set::Channel::Set", "channel(Model&,const Model::SetExprArgs&,const Model::SetExprArgs&)",
            set_shape(4, 0, 1),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                channel(m, v.set_args(0, 2), v.set_args(2, 2));
            },
            [](Space& home, const NativeVariables& v, const Posting&) {
                channel(home, v.set_args(0, 2), v.set_args(2, 2));
            },
            default_level());
        (void)new NativeTest(
            "Set::Channel::Boolean", "channel(Model&,const Model::BoolExprArgs&,Model::SetExpr)",
            set_shape(1, 0, 2, 0, 0, 0, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { channel(m, v.bool_args(0, 3), v.sets[0]); },
            [](Space& home, const NativeVariables& v, const Posting&) { channel(home, v.bools, v.sets[0]); },
            default_level(),
            {{{{}, {IntSet(1, 1), IntSet(0, 0)}},
              {{}, {}, {{IntSet(2, 2), IntSet(0, 2)}}},
              {{}, {IntSet(0, 1), IntSet(0, 1), IntSet(0, 0)}, {{IntSet::empty, IntSet(1, 2)}}}},
             {}});
        (void)new NativeTest(
            "Set::Channel::Sorted", "channel_sorted(Model&,const Model::IntExprArgs&,Model::SetExpr)",
            set_shape(1, 1, 3, 2, 1, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                channel_sorted(m, IntExprs(v.ints), v.sets[0]);
            },
            [](Space& home, const NativeVariables& v, const Posting&) { channel_sorted(home, v.ints, v.sets[0]); },
            default_level());
        (void)new PredicateTest(
            "Set::Range", "range(Model&,const Model::IntExprArgs&,Model::SetExpr,Model::SetExpr)",
            set_shape(2, 0, 2, 3, 0, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                range(m, IntExprs(v.ints), v.sets[0], v.sets[1]);
            },
            range_holds, default_level());
        (void)new PredicateTest(
            "Set::Roots", "roots(Model&,const Model::IntExprArgs&,Model::SetExpr,Model::SetExpr)",
            // Native roots excludes the integer value above the set bound
            set_shape(2, 0, roots_set_max, 3, 0, roots_set_max + 1),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                roots(m, IntExprs(v.ints), v.sets[0], v.sets[1]);
            },
            roots_holds, default_level());
        (void)new NativeTest(
            "Set::Roots::Native", "roots(Model&,const Model::IntExprArgs&,Model::SetExpr,Model::SetExpr)",
            set_shape(2, 0, roots_set_max, 3, 0, roots_set_max + 1),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                roots(m, IntExprs(v.ints), v.sets[0], v.sets[1]);
            },
            [](Space& home, const NativeVariables& v, const Posting&) { roots(home, v.ints, v.sets[0], v.sets[1]); },
            default_level());
        (void)new NativeTest(
            "Set::Roots::NativeShared", "roots(Model&,const Model::IntExprArgs&,Model::SetExpr,Model::SetExpr)",
            set_shape(1, 0, roots_set_max, 3, 0, roots_set_max + 1),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                roots(m, IntExprs(v.ints), v.sets[0], v.sets[0]);
            },
            [](Space& home, const NativeVariables& v, const Posting&) { roots(home, v.ints, v.sets[0], v.sets[0]); },
            default_level());
        (void)new PredicateTest(
            "Set::Roots::Shared", "roots(Model&,const Model::IntExprArgs&,Model::SetExpr,Model::SetExpr)",
            set_shape(1, 0, roots_set_max, 3, 0, roots_set_max + 1),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                roots(m, IntExprs(v.ints), v.sets[0], v.sets[0]);
            },
            roots_shared_holds, default_level());
        (void)new PredicateTest(
            "Set::Roots::Single", "roots(Model&,const Model::IntExprArgs&,Model::SetExpr,Model::SetExpr)",
            // Native roots channels through a single set and fixes x to 0
            set_shape(2, 0, 0, 1, 0, 1),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                roots(m, IntExprs(v.ints), v.sets[0], v.sets[1]);
            },
            roots_single_holds, default_level());
    }

    /// The offset of the FlatZinc set adapters
    constexpr int set_offset = 1;

    /// Whether x0..x2 and sets s0, s1 meet `x[i] == j + 1` exactly when `i + 1` is in `s[j]`
    bool
    offset_int_set_channel_holds(const Assignment& a) {
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 2; j++)
                if ((a.ints[static_cast<std::size_t>(i)] == j + set_offset) !=
                    contains(a.sets[static_cast<std::size_t>(j)], i + set_offset))
                    return false;
        return true;
    }

    /// Whether `j + 1` is in x[i] exactly when `i + 1` is in y[j], for x = s0, s1 and y = s2, s3
    bool
    offset_inverse_holds(const Assignment& a) {
        for (int i = 0; i < 2; i++)
            for (int j = 0; j < 2; j++)
                if (contains(a.sets[static_cast<std::size_t>(i)], j + set_offset) !=
                    contains(a.sets[2 + static_cast<std::size_t>(j)], i + set_offset))
                    return false;
        return true;
    }

    /// Whether b[i] holds exactly when `i + 1` is in s0
    bool
    offset_link_holds(const Assignment& a) {
        for (int i = 0; i < 3; i++)
            if ((a.bools[static_cast<std::size_t>(i)] == 1) != contains(a.sets[0], i + set_offset))
                return false;
        return true;
    }

    /// Whether s1 holds the values x[i - 1] for i in s0, every i naming an integer
    bool
    offset_range_holds(const Assignment& a) {
        Elements values;
        for (int i : a.sets[0]) {
            const int index = i - set_offset;
            if (index < 0 || std::cmp_greater_equal(index, a.ints.size()))
                return false;
            values.push_back(a.ints[static_cast<std::size_t>(index)]);
        }
        std::ranges::sort(values);
        values.erase(std::ranges::unique(values).begin(), values.end());
        return values == a.sets[1];
    }

    /// Whether s0 holds exactly the positions `i + 1` for which s1 holds x[i]
    bool
    offset_roots_holds(const Assignment& a) {
        Elements positions;
        for (std::size_t i = 0; i < a.ints.size(); i++)
            if (contains(a.sets[1], a.ints[i]))
                positions.push_back(static_cast<int>(i) + set_offset);
        return positions == a.sets[0];
    }

    /**
     * Whether \a result combines with \a sot the \a sets at the positions
     * `i - 1` for i in \a selector; an empty intersection is \a universe
     */
    bool
    offset_selection_holds(SetOpType sot, const std::vector<Elements>& sets, const Elements& selector,
                           const Elements& result, const Elements& universe) {
        Elements combined = sot == SOT_INTERSECTION ? universe : Elements{};
        std::size_t total = 0;
        for (int i : selector) {
            const Elements& x = sets[static_cast<std::size_t>(i - set_offset)];
            total += x.size();
            Elements next;
            if (sot == SOT_INTERSECTION)
                std::ranges::set_intersection(combined, x, std::back_inserter(next));
            else
                std::ranges::set_union(combined, x, std::back_inserter(next));
            combined = std::move(next);
        }
        if (sot == SOT_DISJOINT_UNION && total != combined.size())
            return false;
        return combined == result;
    }

    void
    create_flatzinc_adapters() {
        (void)new PredicateTest(
            "Set::FlatZinc::Channel::Integer",
            "gecode_int_set_channel(Model&,const Model::IntExprArgs&,int,const Model::SetExprArgs&,int,IntPropLevel)",
            set_shape(2, 1, 3, 3, 1, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                gecode_int_set_channel(m, IntExprs(v.ints), set_offset, v.set_args(0, 2), set_offset, p.ipl);
            },
            offset_int_set_channel_holds, default_level());
        (void)new PredicateTest(
            "Set::FlatZinc::Channel::Set",
            "gecode_inverse_set(Model&,const Model::SetExprArgs&,const Model::SetExprArgs&,int,int,IntPropLevel)",
            set_shape(4, 1, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                gecode_inverse_set(m, v.set_args(0, 2), v.set_args(2, 2), set_offset, set_offset, p.ipl);
            },
            offset_inverse_holds, default_level());
        (void)new PredicateTest(
            "Set::FlatZinc::Channel::Boolean",
            "gecode_link_set_to_booleans(Model&,Model::SetExpr,const Model::BoolExprArgs&,int,IntPropLevel)",
            set_shape(1, 1, 3, 0, 0, 0, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                gecode_link_set_to_booleans(m, v.sets[0], v.bool_args(0, 3), set_offset, p.ipl);
            },
            offset_link_holds, default_level());
        (void)new PredicateTest(
            "Set::FlatZinc::Range",
            "gecode_range(Model&,const Model::IntExprArgs&,int,Model::SetExpr,Model::SetExpr,IntPropLevel)",
            set_shape(2, 0, 3, 3, 0, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                gecode_range(m, IntExprs(v.ints), set_offset, v.sets[0], v.sets[1], p.ipl);
            },
            offset_range_holds, default_level());
        // Integers above the bound of the sets are kept, unlike native roots
        (void)new PredicateTest(
            "Set::FlatZinc::Roots",
            "gecode_roots(Model&,const Model::IntExprArgs&,int,Model::SetExpr,Model::SetExpr,IntPropLevel)",
            set_shape(2, 0, 2, 3, 0, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                gecode_roots(m, IntExprs(v.ints), set_offset, v.sets[0], v.sets[1], p.ipl);
            },
            offset_roots_holds, default_level());
        const IntSet universe(1, 2);
        const Elements universe_elements{1, 2};
        const std::vector<IntSet> constants{IntSet({1}), IntSet({1, 2})};
        const std::vector<Elements> constant_elements{{1}, {1, 2}};
        for (SetOpType sot : {SOT_UNION, SOT_INTERSECTION, SOT_DISJOINT_UNION}) {
            // s0, s1 the array, s2 the selector, s3 the result
            (void)new PredicateTest(
                "Set::FlatZinc::Element::Variable::" + set_operation_name(sot),
                "gecode_array_set_element(Model&,SetOpType,const Model::SetExprArgs&,int,Model::SetExpr,"
                "Model::SetExpr,const IntSet&,IntPropLevel)",
                set_shape(4, 1, 2),
                [sot, universe](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    gecode_array_set_element(m, sot, v.set_args(0, 2), set_offset, v.sets[2], v.sets[3], universe,
                                             p.ipl);
                },
                [sot, universe_elements](const Assignment& a) {
                    return offset_selection_holds(sot, {a.sets[0], a.sets[1]}, a.sets[2], a.sets[3], universe_elements);
                },
                default_level());
            // s0 the selector, s1 the result
            (void)new PredicateTest(
                "Set::FlatZinc::Element::Constant::" + set_operation_name(sot),
                "gecode_array_set_element(Model&,SetOpType,const IntSetArgs&,int,Model::SetExpr,"
                "Model::SetExpr,const IntSet&,IntPropLevel)",
                set_shape(2, 1, 2),
                [sot, constants, universe](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    gecode_array_set_element(m, sot, constants, set_offset, v.sets[0], v.sets[1], universe, p.ipl);
                },
                [sot, constant_elements, universe_elements](const Assignment& a) {
                    return offset_selection_holds(sot, constant_elements, a.sets[0], a.sets[1], universe_elements);
                },
                default_level());
        }
    }

    /// Register the set semantic tests
    class Create {
    public:
        Create() {
            create_relations();
            create_expressions();
            create_integer_views();
            create_structure();
            create_counting();
            create_members();
            create_elements();
            create_channels();
            create_flatzinc_adapters();
        }
    };

    Create create;

}} // namespace Test::Model::Semantic

#endif

// STATISTICS: test-model
