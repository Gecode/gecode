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

#include <algorithm>
#include <gecode/model/flatzinc.hh>
#include <utility>

namespace Test::Model::Semantic { namespace {

    using namespace Gecode;

    /// Return the number of present \a values in \a set
    int
    count_present(const std::vector<int>& values, const std::vector<int>& present, const IntSet& set) {
        int n = 0;
        for (std::size_t i = 0; i < values.size(); i++)
            if ((present[i] == 1) && set.in(values[i]))
                n++;
        return n;
    }

    /// Return the number of \a values in \a set
    int
    count_values(const std::vector<int>& values, const IntSet& set) {
        return count_present(values, std::vector<int>(values.size(), 1), set);
    }

    /// Whether every present value lies in \a set
    bool
    present_values_in(const std::vector<int>& values, const std::vector<int>& present, const IntSet& set) {
        return count_present(values, present, set) ==
               count_present(values, present, IntSet(Int::Limits::min, Int::Limits::max));
    }

    /// Whether no present \a t occurs before the first present \a s
    bool
    present_values_precede(const std::vector<int>& values, const std::vector<int>& present, int s, int t) {
        for (std::size_t i = 0; i < values.size(); i++)
            if (present[i] == 1) {
                if (values[i] == s)
                    return true;
                if (values[i] == t)
                    return false;
            }
        return true;
    }

    /// The pairs of the integer tables over [0,2]
    const std::vector<std::vector<int>> int_tuples = {{0, 1}, {1, 2}, {2, 0}, {1, 1}};
    /// The pairs of the Boolean tables
    const std::vector<std::vector<int>> bool_tuples = {{0, 1}, {1, 1}};

    /// Return the finalized table of \a tuples, each of \a arity values
    TupleSet
    tuple_set(int arity, const std::vector<std::vector<int>>& tuples) {
        TupleSet t(arity);
        for (const std::vector<int>& tuple : tuples)
            t.add(IntArgs(tuple));
        t.finalize();
        return t;
    }

    /// Whether \a values is one of \a tuples
    bool
    is_tuple(const std::vector<int>& values, const std::vector<std::vector<int>>& tuples) {
        return std::ranges::find(tuples, values) != tuples.end();
    }

    void
    create_counts() {
        const IntSet set({1, 3});
        for (IntRelType irt : all_relations()) {
            const std::string r = relation_name(irt);
            (void)new NativeTest(
                "Int::Count::Variable::" + r,
                "count(Model&,const Model::IntExprArgs&,const Model::IntExpr&,"
                "IntRelType,const Model::IntExpr&,IntPropLevel)",
                {4, 0, 2, 0},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    count(m, v.int_args(0, 2), v.ints[2], irt, v.ints[3], p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    count(home, v.int_args(0, 2), v.ints[2], irt, v.ints[3], p.ipl);
                });
            (void)new NativeTest(
                "Int::Count::Constant::" + r,
                "count(Model&,const Model::IntExprArgs&,const Model::IntExpr&,"
                "IntRelType,const Model::IntExpr&,IntPropLevel)",
                {3, 0, 2, 0},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    count(m, v.int_args(0, 3), 1, irt, 2, p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    count(home, v.int_args(0, 3), 1, irt, 2, p.ipl);
                });
            (void)new NativeTest(
                "Int::Count::Set::" + r,
                "count(Model&,const Model::IntExprArgs&,const IntSet&,IntRelType,"
                "const Model::IntExpr&,IntPropLevel)",
                {4, 0, 3, 0},
                [irt, set](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    count(m, v.int_args(0, 3), set, irt, v.ints[3], p.ipl);
                },
                [irt, set](Space& home, const NativeVariables& v, const Posting& p) {
                    count(home, v.int_args(0, 3), set, irt, v.ints[3], p.ipl);
                });
            (void)new NativeTest(
                "Int::Count::Matches::" + r,
                "count(Model&,const Model::IntExprArgs&,const IntArgs&,IntRelType,"
                "const Model::IntExpr&,IntPropLevel)",
                {3, 0, 2, 0},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    count(m, v.int_args(0, 2), IntArgs{1, 2}, irt, v.ints[2], p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    count(home, v.int_args(0, 2), IntArgs{1, 2}, irt, v.ints[2], p.ipl);
                });
        }
        for (IntRelType irt : {IRT_EQ, IRT_LQ}) {
            const std::string r = relation_name(irt);
            // x0, x1 counted, x2 the value, x3 the result
            (void)new PredicateTest(
                "Int::Count::Variable::Reified::" + r,
                "count(Model&,const Model::IntExprArgs&,const Model::IntExpr&,"
                "IntRelType,const Model::IntExpr&,Model::Reify,IntPropLevel)",
                {4, 0, 2, 0, Reification::Modes},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    count(m, v.int_args(0, 2), v.ints[2], irt, v.ints[3], v.reify(p.mode), p.ipl);
                },
                [irt](const Assignment& a) {
                    return holds(count_values(slice(a.ints, 0, 2), IntSet(a.ints[2], a.ints[2])), irt, a.ints[3]);
                });
            // x0..x2 counted when b0..b2, x3 the value, x4 the result
            (void)new PredicateTest(
                "Int::Count::Variable::Optional::" + r,
                "count(Model&,const Model::OptionalIntExprArgs&,"
                "const Model::IntExpr&,IntRelType,const Model::IntExpr&,"
                "IntPropLevel)",
                {5, 0, 2, 3},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    count(m, v.optional_int_args(0, 0, 3), v.ints[3], irt, v.ints[4], p.ipl);
                },
                [irt](const Assignment& a) {
                    return holds(count_present(slice(a.ints, 0, 3), a.bools, IntSet(a.ints[3], a.ints[3])), irt,
                                 a.ints[4]);
                });
            (void)new PredicateTest(
                "Int::Count::Set::Optional::" + r,
                "count(Model&,const Model::OptionalIntExprArgs&,const IntSet&,"
                "IntRelType,const Model::IntExpr&,IntPropLevel)",
                {4, 0, 2, 3},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    count(m, v.optional_int_args(0, 0, 3), IntSet({1, 2}), irt, v.ints[3], p.ipl);
                },
                [irt](const Assignment& a) {
                    return holds(count_present(slice(a.ints, 0, 3), a.bools, IntSet({1, 2})), irt, a.ints[3]);
                });
        }
        (void)new NativeTest(
            "Int::Count::Cardinalities",
            "count(Model&,const Model::IntExprArgs&,const IntSetArgs&,"
            "IntPropLevel)",
            {3, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                count(m, v.int_args(0, 3), IntSetArgs{IntSet(0, 1), IntSet(1, 2), IntSet(0, 0)}, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                count(home, v.int_args(0, 3), IntSetArgs{IntSet(0, 1), IntSet(1, 2), IntSet(0, 0)}, p.ipl);
            });
    }

    /// The values whose occurrences the cardinality registrations count
    const IntArgs cover{0, 2};

    /**
     * Post an open cardinality natively: count[i] occurrences of cover[i];
     * a closed one also allows no other value
     */
    void
    native_cardinality(Space& home, const IntVarArgs& x, const IntVarArgs& counts, bool closed, IntPropLevel ipl) {
        if (closed) {
            count(home, x, counts, cover, ipl);
            return;
        }
        for (int i = 0; i < cover.size(); i++)
            count(home, x, cover[i], IRT_EQ, counts[i], ipl);
    }

    /// Post cardinality bounds natively, closed or open as for counts
    void
    native_cardinality_bounds(Space& home, const IntVarArgs& x, const IntArgs& low, const IntArgs& up, bool closed,
                              IntPropLevel ipl) {
        if (closed) {
            IntSetArgs bounds(cover.size());
            for (int i = 0; i < cover.size(); i++)
                bounds[i] = IntSet(low[i], up[i]);
            count(home, x, bounds, cover, ipl);
            return;
        }
        for (int i = 0; i < cover.size(); i++) {
            count(home, x, cover[i], IRT_GQ, low[i], ipl);
            count(home, x, cover[i], IRT_LQ, up[i], ipl);
        }
    }

    /**
     * Whether the present values have \a counts occurrences of the cover
     * values, and with \a closed take no other value
     */
    bool
    optional_cardinality_holds(const std::vector<int>& values, const std::vector<int>& present,
                               const std::vector<int>& counts, bool closed) {
        for (int i = 0; i < cover.size(); i++)
            if (count_present(values, present, IntSet(cover[i], cover[i])) != counts[static_cast<std::size_t>(i)])
                return false;
        return !closed || present_values_in(values, present, IntSet(cover));
    }

    /// Whether the present values meet the bounds \a low and \a up
    bool
    optional_cardinality_bounds_hold(const std::vector<int>& values, const std::vector<int>& present,
                                     const IntArgs& low, const IntArgs& up, bool closed) {
        for (int i = 0; i < cover.size(); i++) {
            const int n = count_present(values, present, IntSet(cover[i], cover[i]));
            if ((n < low[i]) || (n > up[i]))
                return false;
        }
        return !closed || present_values_in(values, present, IntSet(cover));
    }

    /**
     * Probes for x0..x2 over [0,2] with the counts x3, x4 of 0 and 2: two
     * entries fixed to 0, both counts fixed to 0, or both counts fixed to 1
     */
    Propagation
    cardinality_count_probes() {
        const IntSet any(0, 2);
        return {{{{IntSet(0, 0), IntSet(0, 0)}},
                 {{any, any, any, IntSet(0, 0), IntSet(0, 0)}},
                 {{any, any, any, IntSet(1, 1), IntSet(1, 1)}}},
                {}};
    }

    /**
     * Probes for x0..x2 over [0,2] against the bounds of 0 and 2: one entry
     * fixed to 0, and with \a closed also two entries fixed to 1.
     *
     * An open cover is closed into one value GCC, as the former FlatZinc
     * poster did. At IPL_VAL that GCC does not fix x2 to 2 when x0 and x1
     * are 1, while the per-value counts of the reference do.
     */
    Propagation
    cardinality_bound_probes(bool closed) {
        Propagation propagation{{{{IntSet(0, 0)}}}, {}};
        if (closed)
            propagation.probes.push_back({{IntSet(1, 1), IntSet(1, 1)}});
        return propagation;
    }

    void
    create_cardinalities() {
        const IntArgs low{0, 1}, up{1, 2};
        const IntSetArgs occurrences{IntSet(0, 1), IntSet(1, 2)};
        // x0..x2 counted, x3 and x4 the counts of 0 and 2
        (void)new NativeTest(
            "Int::Cardinality::Counts::Closed",
            "count(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "const IntArgs&,IntPropLevel)",
            {5, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                count(m, v.int_args(0, 3), v.int_args(3, 2), cover, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                native_cardinality(home, v.int_args(0, 3), v.int_args(3, 2), true, p.ipl);
            },
            all_levels(), cardinality_count_probes());
        (void)new NativeTest(
            "Int::Cardinality::Counts::Open",
            "gecode_global_cardinality(Model&,const Model::IntExprArgs&,"
            "const IntArgs&,const Model::IntExprArgs&,IntPropLevel)",
            {5, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                gecode_global_cardinality(m, v.int_args(0, 3), cover, v.int_args(3, 2), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                native_cardinality(home, v.int_args(0, 3), v.int_args(3, 2), false, p.ipl);
            },
            all_levels(), cardinality_count_probes());
        (void)new NativeTest(
            "Int::Cardinality::Bounds::Closed",
            "count(Model&,const Model::IntExprArgs&,const IntSetArgs&,"
            "const IntArgs&,IntPropLevel)",
            {3, 0, 2, 0},
            [occurrences](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                count(m, v.int_args(0, 3), occurrences, cover, p.ipl);
            },
            [low, up](Space& home, const NativeVariables& v, const Posting& p) {
                native_cardinality_bounds(home, v.int_args(0, 3), low, up, true, p.ipl);
            },
            all_levels(), cardinality_bound_probes(true));
        (void)new NativeTest(
            "Int::Cardinality::Bounds::Open",
            "gecode_global_cardinality(Model&,const Model::IntExprArgs&,"
            "const IntArgs&,const IntArgs&,const IntArgs&,IntPropLevel)",
            {3, 0, 2, 0},
            [low, up](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                gecode_global_cardinality(m, v.int_args(0, 3), cover, low, up, p.ipl);
            },
            [low, up](Space& home, const NativeVariables& v, const Posting& p) {
                native_cardinality_bounds(home, v.int_args(0, 3), low, up, false, p.ipl);
            },
            all_levels(), cardinality_bound_probes(false));
        (void)new PredicateTest(
            "Int::Cardinality::Counts::Optional::Closed",
            "count(Model&,const Model::OptionalIntExprArgs&,"
            "const Model::IntExprArgs&,const IntArgs&,IntPropLevel)",
            {5, 0, 2, 3},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                count(m, v.optional_int_args(0, 0, 3), v.int_args(3, 2), cover, p.ipl);
            },
            [](const Assignment& a) {
                return optional_cardinality_holds(slice(a.ints, 0, 3), a.bools, slice(a.ints, 3, 2), true);
            });
        (void)new PredicateTest(
            "Int::Cardinality::Counts::Optional::Open",
            "gecode_global_cardinality(Model&,const Model::OptionalIntExprArgs&,"
            "const IntArgs&,const Model::IntExprArgs&,IntPropLevel)",
            {5, 0, 2, 3},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                gecode_global_cardinality(m, v.optional_int_args(0, 0, 3), cover, v.int_args(3, 2), p.ipl);
            },
            [](const Assignment& a) {
                return optional_cardinality_holds(slice(a.ints, 0, 3), a.bools, slice(a.ints, 3, 2), false);
            });
        (void)new PredicateTest(
            "Int::Cardinality::Bounds::Optional::Closed",
            "count(Model&,const Model::OptionalIntExprArgs&,const IntSetArgs&,"
            "const IntArgs&,IntPropLevel)",
            {3, 0, 2, 3},
            [occurrences](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                count(m, v.optional_int_args(0, 0, 3), occurrences, cover, p.ipl);
            },
            [low, up](const Assignment& a) {
                return optional_cardinality_bounds_hold(a.ints, a.bools, low, up, true);
            });
        (void)new PredicateTest(
            "Int::Cardinality::Bounds::Optional::Open",
            "gecode_global_cardinality(Model&,const Model::OptionalIntExprArgs&,"
            "const IntArgs&,const IntArgs&,const IntArgs&,IntPropLevel)",
            {3, 0, 2, 3},
            [low, up](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                gecode_global_cardinality(m, v.optional_int_args(0, 0, 3), cover, low, up, p.ipl);
            },
            [low, up](const Assignment& a) {
                return optional_cardinality_bounds_hold(a.ints, a.bools, low, up, false);
            });
    }

    /// The site distances of the minimum-distance registrations
    IntDistance
    site_distances() {
        return IntDistance(3, IntArgs{0, 1, 3, 1, 0, 2, 3, 2, 0});
    }

    void
    create_distances() {
        (void)new NativeTest(
            "Int::Distance::Inter::Variable",
            "inter_distance(Model&,const Model::IntExprArgs&,"
            "const Model::IntExpr&,IntPropLevel)",
            {4, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                inter_distance(m, v.int_args(0, 3), v.ints[3], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                inter_distance(home, v.int_args(0, 3), v.ints[3], p.ipl);
            });
        (void)new NativeTest(
            "Int::Distance::Inter::Constant",
            "inter_distance(Model&,const Model::IntExprArgs&,"
            "const Model::IntExpr&,IntPropLevel)",
            {3, 0, 4, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                inter_distance(m, v.int_args(0, 3), 2, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                inter_distance(home, v.int_args(0, 3), 2, p.ipl);
            });
        (void)new NativeTest(
            "Int::Distance::Inter::Constant::Singleton",
            "inter_distance(Model&,const Model::IntExprArgs&,"
            "const Model::IntExpr&,IntPropLevel)",
            {1, 0, 4, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                inter_distance(m, v.int_args(0, 1), 2, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                inter_distance(home, v.int_args(0, 1), 2, p.ipl);
            });
        // x0 the position, x1 the separation
        (void)new NativeTest(
            "Int::Distance::Inter::Variable::Singleton",
            "inter_distance(Model&,const Model::IntExprArgs&,"
            "const Model::IntExpr&,IntPropLevel)",
            {2, -1, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                inter_distance(m, v.int_args(0, 1), v.ints[1], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                inter_distance(home, v.int_args(0, 1), v.ints[1], p.ipl);
            });
        (void)new NativeTest(
            "Int::Distance::Inter::Variable::Empty",
            "inter_distance(Model&,const Model::IntExprArgs&,"
            "const Model::IntExpr&,IntPropLevel)",
            {1, -1, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                inter_distance(m, Gecode::Model::IntExprArgs(), v.ints[0], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                inter_distance(home, IntVarArgs(), v.ints[0], p.ipl);
            });
        const IntArgs requirements{0, 1, 2, 1, 0, 0, 2, 0, 0};
        for (MinDistancePropKind kind : {MDP_SINGLE, MDP_DECOMPOSED}) {
            const std::string k = kind == MDP_SINGLE ? "Single" : "Decomposed";
            // x0..x2 sites, x3 the minimum distance
            (void)new NativeTest(
                "Int::Distance::Minimum::" + k,
                "minimum_distance(Model&,const Model::IntExprArgs&,"
                "const Model::IntExpr&,const IntDistance&,IntPropLevel,"
                "MinDistancePropKind)",
                {4, 0, 3, 0},
                [kind](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    minimum_distance(m, v.int_args(0, 3), v.ints[3], site_distances(), p.ipl, kind);
                },
                [kind](Space& home, const NativeVariables& v, const Posting& p) {
                    minimum_distance(home, v.int_args(0, 3), v.ints[3], site_distances(), p.ipl, kind);
                });
            (void)new NativeTest(
                "Int::Distance::Minimum::Requirements::" + k,
                "minimum_distance(Model&,const Model::IntExprArgs&,"
                "const Model::IntExpr&,const IntDistance&,const IntArgs&,"
                "IntPropLevel,MinDistancePropKind)",
                {4, 0, 3, 0},
                [kind, requirements](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    minimum_distance(m, v.int_args(0, 3), v.ints[3], site_distances(), requirements, p.ipl, kind);
                },
                [kind, requirements](Space& home, const NativeVariables& v, const Posting& p) {
                    minimum_distance(home, v.int_args(0, 3), v.ints[3], site_distances(), requirements, p.ipl, kind);
                });
            // Sites x0, x0, x1 and the minimum distance x2
            (void)new NativeTest(
                "Int::Distance::Minimum::Repeated::" + k,
                "minimum_distance(Model&,const Model::IntExprArgs&,"
                "const Model::IntExpr&,const IntDistance&,IntPropLevel,"
                "MinDistancePropKind)",
                {3, 0, 3, 0},
                [kind](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    minimum_distance(m, {v.ints[0], v.ints[0], v.ints[1]}, v.ints[2], site_distances(), p.ipl, kind);
                },
                [kind](Space& home, const NativeVariables& v, const Posting& p) {
                    minimum_distance(home, IntVarArgs({v.ints[0], v.ints[0], v.ints[1]}), v.ints[2], site_distances(),
                                     p.ipl, kind);
                });
            // The minimum distance x2 is also a site
            (void)new NativeTest(
                "Int::Distance::Minimum::ResultSite::" + k,
                "minimum_distance(Model&,const Model::IntExprArgs&,"
                "const Model::IntExpr&,const IntDistance&,IntPropLevel,"
                "MinDistancePropKind)",
                {3, 0, 2, 0},
                [kind](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    minimum_distance(m, v.int_args(0, 3), v.ints[2], site_distances(), p.ipl, kind);
                },
                [kind](Space& home, const NativeVariables& v, const Posting& p) {
                    minimum_distance(home, v.int_args(0, 3), v.ints[2], site_distances(), p.ipl, kind);
                });
        }
    }

    void
    create_values() {
        for (IntRelType irt : all_relations())
            (void)new NativeTest(
                "Int::NValues::" + relation_name(irt),
                "nvalues(Model&,const Model::IntExprArgs&,IntRelType,Model::IntExpr,"
                "IntPropLevel)",
                {4, 0, 2, 0},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    nvalues(m, v.int_args(0, 3), irt, v.ints[3], p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    nvalues(home, v.int_args(0, 3), irt, v.ints[3], p.ipl);
                });
    }

    void
    create_members() {
        (void)new NativeTest(
            "Int::Member", "member(Model&,const Model::IntExprArgs&,const Model::IntExpr&,IntPropLevel)", {3, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                member(m, v.int_args(0, 2), v.ints[2], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                member(home, v.int_args(0, 2), v.ints[2], p.ipl);
            });
        (void)new NativeTest(
            "Int::Member::Reified",
            "member(Model&,const Model::IntExprArgs&,const Model::IntExpr&,"
            "Model::Reify,IntPropLevel)",
            {3, 0, 2, 0, Reification::Modes},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                member(m, v.int_args(0, 2), v.ints[2], v.reify(p.mode), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                member(home, v.int_args(0, 2), v.ints[2], v.reify(p.mode), p.ipl);
            });
        (void)new NativeTest(
            "Bool::Member",
            "member(Model&,const Model::BoolExprArgs&,Model::BoolExpr,"
            "IntPropLevel)",
            {0, 0, 0, 3},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                member(m, v.bool_args(0, 2), v.bools[2], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                member(home, v.bool_args(0, 2), v.bools[2], p.ipl);
            });
        (void)new NativeTest(
            "Bool::Member::Reified",
            "member(Model&,const Model::BoolExprArgs&,Model::BoolExpr,Model::Reify,"
            "IntPropLevel)",
            {0, 0, 0, 3, Reification::Modes},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                member(m, v.bool_args(0, 2), v.bools[2], v.reify(p.mode), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                member(home, v.bool_args(0, 2), v.bools[2], v.reify(p.mode), p.ipl);
            });
        // x0, x1 present when b0, b1; x2 selected; b2 the guard
        (void)new PredicateTest(
            "Int::Member::Optional",
            "member(Model&,const Model::OptionalIntExprArgs&,"
            "const Model::IntExpr&,Model::BoolExpr,IntPropLevel)",
            {3, 0, 2, 3},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                member(m, v.optional_int_args(0, 0, 2), v.ints[2], v.bools[2], p.ipl);
            },
            [](const Assignment& a) {
                return (a.bools[2] == 0) ||
                       (count_present(slice(a.ints, 0, 2), a.bools, IntSet(a.ints[2], a.ints[2])) > 0);
            });
        // b0, b1 present when b2, b3; b4 selected; b5 the guard
        (void)new PredicateTest(
            "Bool::Member::Optional",
            "member(Model&,const Model::OptionalBoolExprArgs&,"
            "const Model::BoolExpr&,Model::BoolExpr,IntPropLevel)",
            {0, 0, 0, 6},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                member(m, v.optional_bool_args(0, 2, 2), v.bools[4], v.bools[5], p.ipl);
            },
            [](const Assignment& a) {
                return (a.bools[5] == 0) ||
                       (count_present(slice(a.bools, 0, 2), slice(a.bools, 2, 2), IntSet(a.bools[4], a.bools[4])) > 0);
            });
    }

    /// Whether every window of two positions has exactly one present 1 or 2
    bool
    optional_sequence_holds(const Assignment& a) {
        for (int first = 0; first + 2 <= 4; first++)
            if (count_present(slice(a.ints, first, 2), slice(a.bools, first, 2), IntSet({1, 2})) != 1)
                return false;
        return true;
    }

    void
    create_sequences() {
        (void)new NativeTest(
            "Int::Sequence",
            "sequence(Model&,const Model::IntExprArgs&,const IntSet&,int,int,int,"
            "IntPropLevel)",
            {4, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                sequence(m, v.int_args(0, 4), IntSet({1, 2}), 2, 1, 1, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                sequence(home, v.int_args(0, 4), IntSet({1, 2}), 2, 1, 1, p.ipl);
            });
        (void)new NativeTest(
            "Bool::Sequence",
            "sequence(Model&,const Model::BoolExprArgs&,const IntSet&,int,int,"
            "int,IntPropLevel)",
            {0, 0, 0, 5},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                sequence(m, v.bool_args(0, 5), IntSet(1, 1), 3, 1, 2, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                sequence(home, v.bool_args(0, 5), IntSet(1, 1), 3, 1, 2, p.ipl);
            });
        (void)new PredicateTest(
            "Int::Sequence::Optional",
            "sequence(Model&,const Model::OptionalIntExprArgs&,const IntSet&,int,"
            "int,int,IntPropLevel)",
            {4, 0, 2, 4},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                sequence(m, v.optional_int_args(0, 0, 4), IntSet({1, 2}), 2, 1, 1, p.ipl);
            },
            optional_sequence_holds);
    }

    void
    create_precedences() {
        (void)new NativeTest(
            "Int::Precede::Pair", "precede(Model&,const Model::IntExprArgs&,int,int,IntPropLevel)", {4, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                precede(m, v.int_args(0, 4), 1, 2, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                precede(home, v.int_args(0, 4), 1, 2, p.ipl);
            });
        (void)new NativeTest(
            "Int::Precede::Chain",
            "precede(Model&,const Model::IntExprArgs&,const IntArgs&,"
            "IntPropLevel)",
            {4, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                precede(m, v.int_args(0, 4), IntArgs{0, 1, 2}, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                precede(home, v.int_args(0, 4), IntArgs{0, 1, 2}, p.ipl);
            });
        (void)new PredicateTest(
            "Int::Precede::Pair::Optional",
            "precede(Model&,const Model::OptionalIntExprArgs&,int,int,"
            "IntPropLevel)",
            {3, 0, 2, 3},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                precede(m, v.optional_int_args(0, 0, 3), 1, 2, p.ipl);
            },
            [](const Assignment& a) { return present_values_precede(a.ints, a.bools, 1, 2); });
        (void)new PredicateTest(
            "Int::Precede::Chain::Optional",
            "precede(Model&,const Model::OptionalIntExprArgs&,const IntArgs&,"
            "IntPropLevel)",
            {3, 0, 2, 3},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                precede(m, v.optional_int_args(0, 0, 3), IntArgs{0, 1, 2}, p.ipl);
            },
            [](const Assignment& a) {
                return present_values_precede(a.ints, a.bools, 0, 1) && present_values_precede(a.ints, a.bools, 1, 2);
            });
        // The values 1, 2, 3 of the domain [0,3] form the chain
        (void)new NativeTest(
            "Int::Precede::SeqChain", "seq_precede_chain(Model&,const Model::IntExprArgs&,IntPropLevel)", {4, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                seq_precede_chain(m, v.int_args(0, 4), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                precede(home, v.int_args(0, 4), IntArgs{1, 2, 3}, p.ipl);
            });
    }

    void
    create_channels() {
        (void)new NativeTest(
            "Int::Channel::Bool", "channel(Model&,Model::BoolExpr,const Model::IntExpr&,IntPropLevel)", {1, -1, 2, 1},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                channel(m, v.bools[0], v.ints[0], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                channel(home, v.bools[0], v.ints[0], p.ipl);
            });
        (void)new NativeTest(
            "Int::Channel::Inverse",
            "channel(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "IntPropLevel)",
            {6, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                channel(m, v.int_args(0, 3), v.int_args(3, 3), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                channel(home, v.int_args(0, 3), v.int_args(3, 3), p.ipl);
            });
        // x0 = 2 makes value propagation remove 2 from x1 and x2, and the
        // hole in x0 makes domain propagation remove 2 from y1.
        (void)new NativeTest(
            "Int::Channel::Inverse::Offsets",
            "channel(Model&,const Model::IntExprArgs&,int,"
            "const Model::IntExprArgs&,int,IntPropLevel)",
            {6, 0, 4, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                channel(m, v.int_args(0, 3), 1, v.int_args(3, 3), 2, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                channel(home, v.int_args(0, 3), 1, v.int_args(3, 3), 2, p.ipl);
            },
            all_levels(), {{{{IntSet(2, 2)}}, {{IntSet({1, 3})}}}, {IPL_VAL, IPL_DOM}});
        (void)new PredicateTest(
            "Int::Channel::Inverse::NegativeOffsets",
            "channel(Model&,const Model::IntExprArgs&,int,"
            "const Model::IntExprArgs&,int,IntPropLevel)",
            {4, -2, 1, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                channel(m, v.int_args(0, 2), -2, v.int_args(2, 2), 0, p.ipl);
            },
            [](const Assignment& a) {
                for (int i = 0; i < 2; i++)
                    if (a.ints[i] < -2 || a.ints[i] > -1 || a.ints[2 + i] < 0 || a.ints[2 + i] > 1)
                        return false;
                for (int i = 0; i < 2; i++)
                    for (int j = 0; j < 2; j++)
                        if ((a.ints[i] + 2 == j) != (a.ints[2 + j] == i))
                            return false;
                return true;
            });
        (void)new NativeTest(
            "Int::Channel::Booleans",
            "channel(Model&,const Model::BoolExprArgs&,"
            "const Model::IntExpr&,int,IntPropLevel)",
            {1, 0, 4, 3},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                channel(m, v.bool_args(0, 3), v.ints[0], 1, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                channel(home, v.bool_args(0, 3), v.ints[0], 1, p.ipl);
            });
        (void)new NativeTest(
            "Int::Channel::Booleans::NegativeOffset",
            "channel(Model&,const Model::BoolExprArgs&,"
            "const Model::IntExpr&,int,IntPropLevel)",
            {1, -2, 1, 3},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                channel(m, v.bool_args(0, 3), v.ints[0], -2, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                channel(home, v.bool_args(0, 3), v.ints[0], -2, p.ipl);
            },
            all_levels(), {{{{}, {IntSet(0, 1), IntSet(0, 0)}}}});
    }

    void
    create_sorts() {
        (void)new NativeTest(
            "Int::Sorted",
            "sorted(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "IntPropLevel)",
            {6, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                sorted(m, v.int_args(0, 3), v.int_args(3, 3), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                sorted(home, v.int_args(0, 3), v.int_args(3, 3), p.ipl);
            });
        (void)new NativeTest(
            "Int::Sorted::Permutation",
            "sorted(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "const Model::IntExprArgs&,IntPropLevel)",
            {6, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                sorted(m, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                sorted(home, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), p.ipl);
            });
    }

    void
    create_clauses() {
        for (BoolOpType op : {BOT_AND, BOT_OR})
            for (int c : {0, 1})
                (void)new NativeTest(
                    "Bool::Clause::" + operation_name(op) + "::" + std::to_string(c),
                    "clause(Model&,BoolOpType,const Model::BoolExprArgs&,"
                    "const Model::BoolExprArgs&,int,IntPropLevel)",
                    {0, 0, 0, 4},
                    [op, c](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                        clause(m, op, v.bool_args(0, 2), v.bool_args(2, 2), c, p.ipl);
                    },
                    [op, c](Space& home, const NativeVariables& v, const Posting& p) {
                        clause(home, op, v.bool_args(0, 2), v.bool_args(2, 2), c, p.ipl);
                    },
                    all_levels(),
                    {{{{}, {IntSet(0, 0), IntSet(0, 0), IntSet(1, 1)}},
                      {{}, {IntSet(1, 1)}},
                      {{}, {IntSet(0, 1), IntSet(0, 1), IntSet(0, 0)}}},
                     {}});
    }

    /// Return a DFA over [0,2] that accepts words without equal neighbours
    DFA
    alternating_dfa() {
        return DFA(0,
                   {{0, 0, 1}, {0, 1, 2}, {0, 2, 3}, {1, 1, 2}, {1, 2, 3}, {2, 0, 1}, {2, 2, 3}, {3, 0, 1}, {3, 1, 2}},
                   {1, 2, 3});
    }

    /// Return a DFA over {0,1} that accepts words without 11 ending in 1
    DFA
    isolated_ones_dfa() {
        return DFA(0, {{0, 0, 0}, {0, 1, 1}, {1, 0, 0}}, {1});
    }

    /// Return the NFA over states 1..2 and symbols \a s, \a s+1 of regular_nfa
    DFA
    last_first_nfa(int s) {
        return DFA::nfa(1, {{1, s, 1}, {1, s, 2}, {1, s + 1, 1}, {2, s + 1, 2}}, {2});
    }

    /// The target sets of last_first_nfa by state and symbol
    std::vector<IntSet>
    last_first_targets() {
        return {IntSet({1, 2}), IntSet(1, 1), IntSet::empty, IntSet(2, 2)};
    }

    void
    create_automata() {
        (void)new NativeTest(
            "Int::Extensional::DFA", "extensional(Model&,const Model::IntExprArgs&,const DFA&,IntPropLevel)",
            {3, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                extensional(m, v.int_args(0, 3), alternating_dfa(), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                extensional(home, v.int_args(0, 3), alternating_dfa(), p.ipl);
            });
        (void)new NativeTest(
            "Bool::Extensional::DFA", "extensional(Model&,const Model::BoolExprArgs&,const DFA&,IntPropLevel)",
            {0, 0, 0, 4},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                extensional(m, v.bool_args(0, 4), isolated_ones_dfa(), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                extensional(home, v.bool_args(0, 4), isolated_ones_dfa(), p.ipl);
            });
        // States 1..3 and symbols 1..2: exactly two 1s; 0 and 3 are no symbol
        (void)new NativeTest(
            "Int::Regular",
            "regular(Model&,const Model::IntExprArgs&,int,int,const IntArgs&,int,"
            "const IntSet&,IntPropLevel)",
            {4, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                regular(m, v.int_args(0, 4), 3, 2, IntArgs{2, 1, 3, 2, 0, 3}, 1, IntSet(3, 3), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                extensional(home, v.int_args(0, 4),
                            DFA(1, {{1, 1, 2}, {1, 2, 1}, {2, 1, 3}, {2, 2, 2}, {3, 2, 3}}, {3}), p.ipl);
            });
        (void)new NativeTest(
            "Int::Regular::NFA",
            "regular_nfa(Model&,const Model::IntExprArgs&,int,int,"
            "const IntSetArgs&,int,const IntSet&,IntPropLevel)",
            {3, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                regular_nfa(m, v.int_args(0, 3), 2, 2, last_first_targets(), 1, IntSet(2, 2), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                extensional(home, v.int_args(0, 3), last_first_nfa(1), p.ipl);
            });
        (void)new NativeTest(
            "Int::Regular::NFA::Symbols",
            "regular_nfa(Model&,const Model::IntExprArgs&,int,int,int,"
            "const IntSetArgs&,int,const IntSet&,IntPropLevel)",
            {3, -1, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                regular_nfa(m, v.int_args(0, 3), 2, 0, 1, last_first_targets(), 1, IntSet(2, 2), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                extensional(home, v.int_args(0, 3), last_first_nfa(0), p.ipl);
            });
    }

    void
    create_tables() {
        const TupleSet ints = tuple_set(2, int_tuples);
        const TupleSet bools = tuple_set(2, bool_tuples);
        (void)new NativeTest(
            "Int::Extensional::Table",
            "extensional(Model&,const Model::IntExprArgs&,const TupleSet&,"
            "IntPropLevel)",
            {2, 0, 2, 0},
            [ints](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                extensional(m, v.int_args(0, 2), ints, p.ipl);
            },
            [ints](Space& home, const NativeVariables& v, const Posting& p) {
                extensional(home, v.int_args(0, 2), ints, p.ipl);
            });
        (void)new NativeTest(
            "Int::Extensional::Table::Reified",
            "extensional(Model&,const Model::IntExprArgs&,const TupleSet&,Model::Reify,"
            "IntPropLevel)",
            {2, 0, 2, 0, Reification::Modes},
            [ints](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                extensional(m, v.int_args(0, 2), ints, v.reify(p.mode), p.ipl);
            },
            [ints](Space& home, const NativeVariables& v, const Posting& p) {
                extensional(home, v.int_args(0, 2), ints, v.reify(p.mode), p.ipl);
            });
        (void)new NativeTest(
            "Bool::Extensional::Table",
            "extensional(Model&,const Model::BoolExprArgs&,const TupleSet&,"
            "IntPropLevel)",
            {0, 0, 0, 2},
            [bools](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                extensional(m, v.bool_args(0, 2), bools, p.ipl);
            },
            [bools](Space& home, const NativeVariables& v, const Posting& p) {
                extensional(home, v.bool_args(0, 2), bools, p.ipl);
            });
        (void)new NativeTest(
            "Bool::Extensional::Table::Reified",
            "extensional(Model&,const Model::BoolExprArgs&,const TupleSet&,"
            "Model::Reify,IntPropLevel)",
            {0, 0, 0, 2, Reification::Modes},
            [bools](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                extensional(m, v.bool_args(0, 2), bools, v.reify(p.mode), p.ipl);
            },
            [bools](Space& home, const NativeVariables& v, const Posting& p) {
                extensional(home, v.bool_args(0, 2), bools, v.reify(p.mode), p.ipl);
            });
        // x0, x1 present when b0, b1; b2 the guard
        (void)new PredicateTest(
            "Int::Extensional::Table::Optional",
            "extensional(Model&,const Model::OptionalIntExprArgs&,"
            "const TupleSet&,Model::BoolExpr,IntPropLevel)",
            {2, 0, 2, 3},
            [ints](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                extensional(m, v.optional_int_args(0, 0, 2), ints, v.bools[2], p.ipl);
            },
            [](const Assignment& a) {
                return (a.bools[2] == 0) || (a.bools[0] == 0) || (a.bools[1] == 0) || is_tuple(a.ints, int_tuples);
            });
        // b0, b1 present when b2, b3; b4 the guard
        (void)new PredicateTest(
            "Bool::Extensional::Table::Optional",
            "extensional(Model&,const Model::OptionalBoolExprArgs&,"
            "const TupleSet&,Model::BoolExpr,IntPropLevel)",
            {0, 0, 0, 5},
            [bools](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                extensional(m, v.optional_bool_args(0, 2, 2), bools, v.bools[4], p.ipl);
            },
            [](const Assignment& a) {
                return (a.bools[4] == 0) || (a.bools[2] == 0) || (a.bools[3] == 0) ||
                       is_tuple(slice(a.bools, 0, 2), bool_tuples);
            });
    }

    /// Return the positions of \a values in nondecreasing order of value, ties in position order
    std::vector<int>
    stable_order(const std::vector<int>& values) {
        std::vector<int> order(values.size());
        for (std::size_t i = 0; i < order.size(); i++)
            order[i] = static_cast<int>(i);
        std::ranges::stable_sort(order, [&values](int a, int b) {
            return values[static_cast<std::size_t>(a)] < values[static_cast<std::size_t>(b)];
        });
        return order;
    }

    /// Whether x3..x5 are the positions of x0..x2, from \a offset, in nondecreasing order of value
    bool
    arg_sort_holds(const Assignment& a, int offset) {
        const std::vector<int> order = stable_order(slice(a.ints, 0, 3));
        for (std::size_t k = 0; k < order.size(); k++)
            if (a.ints[3 + k] != order[k] + offset)
                return false;
        return true;
    }

    /// Whether x4, x5 are the values x0, x1 in nondecreasing order of the keys x2, x3
    bool
    sort_by_holds(const Assignment& a) {
        const std::vector<int> order = stable_order(slice(a.ints, 2, 2));
        for (std::size_t k = 0; k < order.size(); k++)
            if (a.ints[4 + k] != a.ints[static_cast<std::size_t>(order[k])])
                return false;
        return true;
    }

    /// How a sequence of array writes resolves several writes to one position
    enum class WriteOrder {
        Simultaneous, ///< Every write to a position holds
        Sequential    ///< The last write to a position wins
    };

    /**
     * Whether \a result is \a array after writing \a values at \a positions,
     * counted from \a offset, with every position within the array
     */
    bool
    writes_hold(const std::vector<int>& array, const std::vector<int>& positions, const std::vector<int>& values,
                const std::vector<int>& result, int offset, WriteOrder order) {
        std::vector<int> expected = array;
        std::vector<int> written(array.size(), 0);
        for (std::size_t k = 0; k < positions.size(); k++) {
            const int index = positions[k] - offset;
            if (index < 0 || std::cmp_greater_equal(index, array.size()))
                return false;
            const auto i = static_cast<std::size_t>(index);
            if (order == WriteOrder::Simultaneous && written[i] && expected[i] != values[k])
                return false;
            expected[i] = values[k];
            written[i] = 1;
        }
        return expected == result;
    }

    /**
     * Whether x4, x5 are x0, x1 with the value x3 at position x2, counted
     * from \a offset; a position outside the array writes nothing
     */
    bool
    write_holds(const Assignment& a, int offset) {
        std::vector<int> expected = slice(a.ints, 0, 2);
        const int index = a.ints[2] - offset;
        if (index >= 0 && index < 2)
            expected[static_cast<std::size_t>(index)] = a.ints[3];
        return expected == slice(a.ints, 4, 2);
    }

    /// The automaton of the cost_regular test: states 1..3, symbols 1..2
    const IntArgs regular_transitions{2, 1, 3, 2, 0, 3};
    /// The cost of each transition, laid out like regular_transitions
    const IntArgs regular_costs{1, 0, 2, 1, 0, 0};

    /// Whether x0..x2 take the automaton from state 1 to state 3 at cost x3
    bool
    cost_regular_holds(const Assignment& a) {
        int state = 1, cost = 0;
        for (int i = 0; i < 3; i++) {
            const int symbol = a.ints[static_cast<std::size_t>(i)];
            if (symbol < 1 || symbol > 2)
                return false;
            const int t = (state - 1) * 2 + symbol - 1;
            if (regular_transitions[t] == 0)
                return false;
            cost += regular_costs[t];
            state = regular_transitions[t];
        }
        return state == 3 && cost == a.ints[3];
    }

    void
    create_permutations() {
        // x0..x2 values, x3..x5 positions
        (void)new PredicateTest(
            "Int::ArgSort::Offset",
            "arg_sort(Model&,int,const Model::IntExprArgs&,const Model::IntExprArgs&,IntPropLevel)", {6, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                arg_sort(m, 1, v.int_args(0, 3), v.int_args(3, 3), p.ipl);
            },
            [](const Assignment& a) { return arg_sort_holds(a, 1); }, default_level());
        (void)new PredicateTest(
            "Int::ArgSort", "arg_sort(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,IntPropLevel)",
            {6, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                arg_sort(m, v.int_args(0, 3), v.int_args(3, 3), p.ipl);
            },
            [](const Assignment& a) { return arg_sort_holds(a, 0); }, default_level());
        // x0, x1 values, x2, x3 keys, x4, x5 result
        (void)new PredicateTest(
            "Int::SortBy",
            "sort_by(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "IntPropLevel)",
            {6, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                sort_by(m, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), p.ipl);
            },
            sort_by_holds, default_level());
        // x0, x1 array, x2 position, x3 value, x4, x5 result
        for (int offset : {1, 0})
            (void)new PredicateTest(
                offset ? "Int::Write::Offset" : "Int::Write",
                offset ? "write(Model&,int,const Model::IntExprArgs&,const Model::IntExpr&,const Model::IntExpr&,"
                         "const Model::IntExprArgs&,IntPropLevel)"
                       : "write(Model&,const Model::IntExprArgs&,const Model::IntExpr&,const Model::IntExpr&,"
                         "const Model::IntExprArgs&,IntPropLevel)",
                {6, 0, 2, 0},
                [offset](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    if (offset)
                        write(m, offset, v.int_args(0, 2), v.ints[2], v.ints[3], v.int_args(4, 2), p.ipl);
                    else
                        write(m, v.int_args(0, 2), v.ints[2], v.ints[3], v.int_args(4, 2), p.ipl);
                },
                [offset](const Assignment& a) { return write_holds(a, offset); }, default_level());
        // x0, x1 array, x2, x3 positions, x4, x5 values, x6, x7 result
        for (WriteOrder order : {WriteOrder::Simultaneous, WriteOrder::Sequential})
            for (int offset : {1, 0}) {
                const bool sequential = order == WriteOrder::Sequential;
                const std::string function = sequential ? "writes_seq" : "writes";
                const std::string arrays = "const Model::IntExprArgs&,const Model::IntExprArgs&,"
                                           "const Model::IntExprArgs&,const Model::IntExprArgs&,IntPropLevel)";
                std::string signature = function + (offset ? "(Model&,int," : "(Model&,");
                signature += arrays;
                (void)new PredicateTest(
                    std::string(sequential ? "Int::WritesSeq" : "Int::Writes") + (offset ? "::Offset" : ""), signature,
                    {8, offset, offset + 1, 0},
                    [offset, sequential](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                        const auto a = v.int_args(0, 2), i = v.int_args(2, 2), x = v.int_args(4, 2),
                                   o = v.int_args(6, 2);
                        if (sequential && offset)
                            writes_seq(m, offset, a, i, x, o, p.ipl);
                        else if (sequential)
                            writes_seq(m, a, i, x, o, p.ipl);
                        else if (offset)
                            writes(m, offset, a, i, x, o, p.ipl);
                        else
                            writes(m, a, i, x, o, p.ipl);
                    },
                    [offset, order](const Assignment& a) {
                        return writes_hold(slice(a.ints, 0, 2), slice(a.ints, 2, 2), slice(a.ints, 4, 2),
                                           slice(a.ints, 6, 2), offset, order);
                    },
                    default_level());
            }
        // x0..x2 symbols, 0 and 3 none; x3 the cost
        (void)new PredicateTest(
            "Int::Regular::Cost",
            "cost_regular(Model&,const Model::IntExprArgs&,int,int,const IntArgs&,int,const IntSet&,const IntArgs&,"
            "const Model::IntExpr&,IntPropLevel)",
            {4, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                cost_regular(m, v.int_args(0, 3), 3, 2, regular_transitions, 1, IntSet(3, 3), regular_costs, v.ints[3],
                             p.ipl);
            },
            cost_regular_holds);
    }

    /// Register the integer and Boolean global semantic tests
    class Create {
    public:
        Create() {
            create_counts();
            create_cardinalities();
            create_distances();
            create_values();
            create_members();
            create_sequences();
            create_precedences();
            create_channels();
            create_sorts();
            create_clauses();
            create_automata();
            create_tables();
            create_permutations();
        }
    };

    Create create;

}} // namespace Test::Model::Semantic

// STATISTICS: test-model
