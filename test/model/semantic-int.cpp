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

#include <stdexcept>

namespace Test::Model::Semantic { namespace {

    using namespace Gecode;
    using IntExprs = Gecode::Model::IntExprArgs;
    using OptionalInts = Gecode::Model::OptionalIntExprArgs;

    /// Return the Model relation \a a \a irt \a b
    Gecode::Model::IntRelation
    relation(const Gecode::Model::IntExpr& a, IntRelType irt, const Gecode::Model::IntExpr& b) {
        switch (irt) {
        case IRT_EQ:
            return a == b;
        case IRT_NQ:
            return a != b;
        case IRT_LQ:
            return a <= b;
        case IRT_LT:
            return a < b;
        case IRT_GQ:
            return a >= b;
        case IRT_GR:
            return a > b;
        }
        throw std::logic_error("unknown integer relation");
    }

    /// Whether the present values are ordered by \a irt, IRT_LQ or IRT_GQ
    bool
    present_ints_ordered(const Assignment& a, IntRelType irt) {
        bool seen = false;
        int previous = 0;
        for (std::size_t i = 0; i < a.ints.size(); i++) {
            if (a.bools[i] == 0)
                continue;
            if (seen && !holds(previous, irt, a.ints[i]))
                return false;
            seen = true;
            previous = a.ints[i];
        }
        return true;
    }

    /**
     * Probes for a unit sum equal to 3 over [0,3]: x0 in {0,2}, and x0 and
     * x1 in {0,2}. Bounds propagation leaves even values in the last term,
     * which domain propagation removes.
     */
    Propagation
    linear_sum_probes() {
        return {{{{IntSet({0, 2})}}, {{IntSet({0, 2}), IntSet({0, 2})}}}, {IPL_BND, IPL_DOM}};
    }

    /**
     * Probes for a reified relation of two variables over [-1,2]: x0 in
     * {-1,1} and x1 in {0,2}. Domain reasoning decides the control of an
     * equality or disequality, which bounds reasoning and a reified linear
     * leave open.
     */
    Propagation
    reified_pair_probes(IntRelType irt) {
        std::vector<IntPropLevel> distinguished;
        if (irt == IRT_EQ || irt == IRT_NQ)
            distinguished = {IPL_BND, IPL_DOM};
        return {{{{IntSet({-1, 1}), IntSet({0, 2})}}}, distinguished};
    }

    /**
     * Probes for distinct on three variables over [0,3] that give different
     * native domains at IPL_VAL, IPL_BND and IPL_DOM
     */
    Propagation
    distinct_probes() {
        return {{{{IntSet(1, 2), IntSet(1, 2), IntSet(1, 3)}},
                 {{IntSet({1, 3}), IntSet({1, 3}), IntSet(1, 3)}},
                 {{IntSet(1, 1)}}},
                {IPL_VAL, IPL_BND, IPL_DOM}};
    }

    /// Return the distinct probes shifted by the offsets 0, 1, 0
    Propagation
    distinct_offset_probes() {
        return {{{{IntSet(1, 2), IntSet(0, 1), IntSet(1, 3)}},
                 {{IntSet({1, 3}), IntSet({0, 2}), IntSet(1, 3)}},
                 {{IntSet(1, 1)}}},
                {IPL_VAL, IPL_BND, IPL_DOM}};
    }

    /// Return the distinct probes over [0,2] with every entry present
    Propagation
    optional_distinct_probes() {
        const IntSet present(1, 1);
        return {{{{IntSet(0, 1), IntSet(0, 1), IntSet(0, 2)}, {present, present, present}},
                 {{IntSet({0, 2}), IntSet({0, 2}), IntSet(0, 2)}, {present, present, present}},
                 {{IntSet(0, 0)}, {present, present, present}}},
                {IPL_VAL, IPL_BND, IPL_DOM}};
    }

    void
    create_relations() {
        const Shape pair{2, -1, 2, 0};
        const Shape reified_pair{2, -1, 2, 0, Reification::Modes};
        for (IntRelType irt : all_relations()) {
            const std::string r = relation_name(irt);
            (void)new NativeTest(
                "Int::Rel::Relation::" + r, "rel(Model&,const Model::IntRelation&)", pair,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    rel(m, relation(v.ints[0], irt, v.ints[1]));
                },
                [irt](Space& home, const NativeVariables& v, const Posting&) { rel(home, v.ints[0], irt, v.ints[1]); },
                default_level());
            (void)new NativeTest(
                "Int::Rel::Relation::Level::" + r, "rel(Model&,const Model::IntRelation&,IntPropLevel)", pair,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, relation(v.ints[0], irt, v.ints[1]), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.ints[0], irt, v.ints[1], p.ipl);
                });
            (void)new NativeTest(
                "Int::Rel::Relation::Levels::" + r, "rel(Model&,const Model::IntRelation&,const ModelExprPropLevels&)",
                pair,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, relation(v.ints[0], irt, v.ints[1]), ModelExprPropLevels(p.ipl));
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.ints[0], irt, v.ints[1], p.ipl);
                });
            (void)new NativeTest(
                "Int::Rel::Relation::Reified::" + r, "rel(Model&,const Model::IntRelation&,Model::Reify,IntPropLevel)",
                reified_pair,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, relation(v.ints[0], irt, v.ints[1]), v.reify(p.mode), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.ints[0], irt, v.ints[1], v.reify(p.mode), p.ipl);
                },
                all_levels(), reified_pair_probes(irt));
            (void)new NativeTest(
                "Int::Rel::Relation::Constant::" + r, "rel(Model&,const Model::IntRelation&,IntPropLevel)",
                {1, -1, 3, 0},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, relation(Gecode::Model::IntExpr(v.ints[0]), irt, 1), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.ints[0], irt, 1, p.ipl);
                });
            (void)new NativeTest(
                "Int::Rel::Array::" + r, "rel(Model&,const Model::IntExprArgs&,IntRelType,IntPropLevel)", {3, 0, 2, 0},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, IntExprs(v.ints), irt, p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) { rel(home, v.ints, irt, p.ipl); });
            (void)new NativeTest(
                "Int::Rel::Arrays::" + r,
                "rel(Model&,const Model::IntExprArgs&,IntRelType,"
                "const Model::IntExprArgs&,IntPropLevel)",
                {4, 0, 2, 0},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, IntExprs{v.ints[0], v.ints[1]}, irt, IntExprs{v.ints[2], v.ints[3]}, p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, IntVarArgs{v.ints[0], v.ints[1]}, irt, IntVarArgs{v.ints[2], v.ints[3]}, p.ipl);
                });
            (void)new NativeTest(
                "Int::Rel::Direct::" + r,
                "rel(Model&,const Model::IntExpr&,IntRelType,const Model::IntExpr&,IntPropLevel)", pair,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, v.ints[0], irt, v.ints[1], p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.ints[0], irt, v.ints[1], p.ipl);
                });
            (void)new NativeTest(
                "Int::Rel::Direct::Reified::" + r,
                "rel(Model&,const Model::IntExpr&,IntRelType,const Model::IntExpr&,Model::Reify,IntPropLevel)",
                reified_pair,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, v.ints[0], irt, v.ints[1], v.reify(p.mode), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.ints[0], irt, v.ints[1], v.reify(p.mode), p.ipl);
                },
                all_levels(), reified_pair_probes(irt));
            (void)new NativeTest(
                "Int::Rel::Direct::Constant::" + r, "rel(Model&,const Model::IntExpr&,IntRelType,int,IntPropLevel)",
                {1, -1, 3, 0},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, v.ints[0], irt, 1, p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.ints[0], irt, 1, p.ipl);
                });
            (void)new NativeTest(
                "Int::Rel::Direct::Constant::Reified::" + r,
                "rel(Model&,const Model::IntExpr&,IntRelType,int,Model::Reify,IntPropLevel)",
                {1, -1, 3, 0, Reification::Modes},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, v.ints[0], irt, 1, v.reify(p.mode), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.ints[0], irt, 1, v.reify(p.mode), p.ipl);
                });
            (void)new NativeTest(
                "Int::Rel::Array::Constant::" + r, "rel(Model&,const Model::IntExprArgs&,IntRelType,int,IntPropLevel)",
                {3, 0, 2, 0},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, IntExprs(v.ints), irt, 1, p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) { rel(home, v.ints, irt, 1, p.ipl); });
            (void)new NativeTest(
                "Int::Rel::Array::Variable::" + r,
                "rel(Model&,const Model::IntExprArgs&,IntRelType,const Model::IntExpr&,IntPropLevel)", {3, 0, 2, 0},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, v.int_args(0, 2), irt, v.ints[2], p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.int_args(0, 2), irt, v.ints[2], p.ipl);
                });
            // The last entry is also the right side, as native rel allows.
            (void)new NativeTest(
                "Int::Rel::Array::Variable::Aliased::" + r,
                "rel(Model&,const Model::IntExprArgs&,IntRelType,const Model::IntExpr&,IntPropLevel)", {3, 0, 2, 0},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, IntExprs(v.ints), irt, v.ints[2], p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.ints, irt, v.ints[2], p.ipl);
                });
        }
        (void)new NativeTest(
            "Int::Rel::Relation::Reified::Constant", "rel(Model&,const Model::IntRelation&,Model::Reify,IntPropLevel)",
            {1, -1, 3, 0, Reification::Modes},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, v.ints[0] + 1 <= 2, v.reify(p.mode), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                rel(home, v.ints[0], IRT_LQ, 1, v.reify(p.mode), p.ipl);
            });
        (void)new NativeTest(
            "Int::Rel::Relation::Composed", "rel(Model&,const Model::IntRelation&,IntPropLevel)", {3, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, v.ints[0] + 2 * v.ints[1] == v.ints[2], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                linear(home, IntArgs{1, 2, -1}, v.ints, IRT_EQ, 0, p.ipl);
            });
        (void)new NativeTest(
            "Int::Rel::Relation::Sum", "rel(Model&,const Model::IntRelation&,IntPropLevel)", {2, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, v.ints[0] + v.ints[1] == 3, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) { linear(home, v.ints, IRT_EQ, 3, p.ipl); },
            all_levels(), {{{{IntSet({0, 2})}}}, {IPL_BND, IPL_DOM}});
        for (IntRelType irt : {IRT_LQ, IRT_GQ})
            (void)new PredicateTest(
                "Int::Rel::Optional::" + relation_name(irt),
                "rel(Model&,const Model::OptionalIntExprArgs&,IntRelType,"
                "IntPropLevel)",
                {3, 0, 2, 3},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, OptionalInts{{v.ints[0], v.bools[0]}, {v.ints[1], v.bools[1]}, {v.ints[2], v.bools[2]}}, irt,
                        p.ipl);
                },
                [irt](const Assignment& a) { return present_ints_ordered(a, irt); });
    }

    void
    create_linears() {
        const IntArgs a{1, -2, 1};
        const Shape terms{3, 0, 2, 0};
        const Shape reified_terms{3, 0, 2, 0, Reification::Modes};
        const Shape terms_and_right{4, 0, 2, 0};
        const Shape reified_terms_and_right{4, 0, 2, 0, Reification::Modes};
        for (IntRelType irt : all_relations()) {
            const std::string r = relation_name(irt);
            (void)new NativeTest(
                "Int::Linear::Coefficients::Constant::" + r,
                "linear(Model&,const IntArgs&,const Model::IntExprArgs&,IntRelType,"
                "int,IntPropLevel)",
                terms,
                [a, irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, a, IntExprs(v.ints), irt, 1, p.ipl);
                },
                [a, irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, a, v.ints, irt, 1, p.ipl);
                });
            (void)new NativeTest(
                "Int::Linear::Coefficients::Constant::Reified::" + r,
                "linear(Model&,const IntArgs&,const Model::IntExprArgs&,IntRelType,"
                "int,Model::Reify,IntPropLevel)",
                reified_terms,
                [a, irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, a, IntExprs(v.ints), irt, 1, v.reify(p.mode), p.ipl);
                },
                [a, irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, a, v.ints, irt, 1, v.reify(p.mode), p.ipl);
                });
            (void)new NativeTest(
                "Int::Linear::Coefficients::Variable::" + r,
                "linear(Model&,const IntArgs&,const Model::IntExprArgs&,IntRelType,"
                "Model::IntExpr,IntPropLevel)",
                terms_and_right,
                [a, irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, a, IntExprs{v.ints[0], v.ints[1], v.ints[2]}, irt, v.ints[3], p.ipl);
                },
                [a, irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, a, IntVarArgs{v.ints[0], v.ints[1], v.ints[2]}, irt, v.ints[3], p.ipl);
                });
            (void)new NativeTest(
                "Int::Linear::Coefficients::Variable::Reified::" + r,
                "linear(Model&,const IntArgs&,const Model::IntExprArgs&,IntRelType,"
                "Model::IntExpr,Model::Reify,IntPropLevel)",
                reified_terms_and_right,
                [a, irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, a, IntExprs{v.ints[0], v.ints[1], v.ints[2]}, irt, v.ints[3], v.reify(p.mode), p.ipl);
                },
                [a, irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, a, IntVarArgs{v.ints[0], v.ints[1], v.ints[2]}, irt, v.ints[3], v.reify(p.mode),
                           p.ipl);
                });
            (void)new NativeTest(
                "Int::Linear::Unit::Constant::" + r,
                "linear(Model&,const Model::IntExprArgs&,IntRelType,int,"
                "IntPropLevel)",
                terms,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, IntExprs(v.ints), irt, 3, p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, v.ints, irt, 3, p.ipl);
                });
            (void)new NativeTest(
                "Int::Linear::Unit::Constant::Reified::" + r,
                "linear(Model&,const Model::IntExprArgs&,IntRelType,int,Model::Reify,"
                "IntPropLevel)",
                reified_terms,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, IntExprs(v.ints), irt, 3, v.reify(p.mode), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, v.ints, irt, 3, v.reify(p.mode), p.ipl);
                });
            (void)new NativeTest(
                "Int::Linear::Unit::Variable::" + r,
                "linear(Model&,const Model::IntExprArgs&,IntRelType,Model::IntExpr,"
                "IntPropLevel)",
                terms_and_right,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, IntExprs{v.ints[0], v.ints[1], v.ints[2]}, irt, v.ints[3], p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, IntVarArgs{v.ints[0], v.ints[1], v.ints[2]}, irt, v.ints[3], p.ipl);
                });
            (void)new NativeTest(
                "Int::Linear::Unit::Variable::Reified::" + r,
                "linear(Model&,const Model::IntExprArgs&,IntRelType,Model::IntExpr,"
                "Model::Reify,IntPropLevel)",
                reified_terms_and_right,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, IntExprs{v.ints[0], v.ints[1], v.ints[2]}, irt, v.ints[3], v.reify(p.mode), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, IntVarArgs{v.ints[0], v.ints[1], v.ints[2]}, irt, v.ints[3], v.reify(p.mode), p.ipl);
                });
        }
        // Two-term reified linears that are not a unit difference stay linear
        const Shape reified_pair{2, -1, 2, 0, Reification::Modes};
        for (IntRelType irt : {IRT_EQ, IRT_NQ}) {
            const std::string r = relation_name(irt);
            const char* signature = "linear(Model&,const IntArgs&,const Model::IntExprArgs&,IntRelType,"
                                    "int,Model::Reify,IntPropLevel)";
            (void)new NativeTest(
                "Int::Linear::Pair::Offset::Reified::" + r, signature, reified_pair,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, IntArgs{1, -1}, v.int_args(0, 2), irt, 1, v.reify(p.mode), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, IntArgs{1, -1}, v.ints, irt, 1, v.reify(p.mode), p.ipl);
                },
                all_levels(), {reified_pair_probes(irt).probes});
            (void)new NativeTest(
                "Int::Linear::Pair::Scaled::Reified::" + r, signature, reified_pair,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, IntArgs{2, -1}, v.int_args(0, 2), irt, 0, v.reify(p.mode), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, IntArgs{2, -1}, v.ints, irt, 0, v.reify(p.mode), p.ipl);
                },
                all_levels(), {reified_pair_probes(irt).probes});
        }
        (void)new NativeTest(
            "Int::Linear::Unit::Affine",
            "linear(Model&,const Model::IntExprArgs&,IntRelType,int,"
            "IntPropLevel)",
            terms,
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                linear(m, IntExprs{v.ints[0] + 1, v.ints[1], 2 * v.ints[2]}, IRT_EQ, 4, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                linear(home, IntArgs{1, 1, 2}, v.ints, IRT_EQ, 3, p.ipl);
            });
        (void)new NativeTest(
            "Int::Linear::Unit::Probe::Two",
            "linear(Model&,const Model::IntExprArgs&,IntRelType,int,"
            "IntPropLevel)",
            {2, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                linear(m, IntExprs(v.ints), IRT_EQ, 3, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) { linear(home, v.ints, IRT_EQ, 3, p.ipl); },
            all_levels(), linear_sum_probes());
        (void)new NativeTest(
            "Int::Linear::Unit::Probe::Three",
            "linear(Model&,const Model::IntExprArgs&,IntRelType,int,"
            "IntPropLevel)",
            {3, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                linear(m, IntExprs(v.ints), IRT_EQ, 3, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) { linear(home, v.ints, IRT_EQ, 3, p.ipl); },
            all_levels(), linear_sum_probes());
    }

    void
    create_distincts() {
        (void)new NativeTest(
            "Int::Distinct::Plain", "distinct(Model&,const Model::IntExprArgs&,IntPropLevel)", {3, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) { distinct(m, IntExprs(v.ints), p.ipl); },
            [](Space& home, const NativeVariables& v, const Posting& p) { distinct(home, v.ints, p.ipl); },
            all_levels(), distinct_probes());
        (void)new NativeTest(
            "Int::Distinct::Affine", "distinct(Model&,const Model::IntExprArgs&,IntPropLevel)", {3, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                distinct(m, IntExprs{v.ints[0], v.ints[1] + 1, v.ints[2]}, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                distinct(home, IntArgs{0, 1, 0}, v.ints, p.ipl);
            });
        (void)new NativeTest(
            "Int::Distinct::Offsets",
            "distinct(Model&,const IntArgs&,const Model::IntExprArgs&,"
            "IntPropLevel)",
            {3, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                distinct(m, IntArgs{0, 1, 0}, IntExprs(v.ints), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                distinct(home, IntArgs{0, 1, 0}, v.ints, p.ipl);
            },
            all_levels(), distinct_offset_probes());
        (void)new NativeTest(
            "Int::Distinct::Optional", "distinct(Model&,const Model::OptionalIntExprArgs&,IntPropLevel)", {3, 0, 2, 3},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                distinct(m, OptionalInts{{v.ints[0], v.bools[0]}, {v.ints[1], v.bools[1]}, {v.ints[2], v.bools[2]}},
                         p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) { distinct(home, v.bools, v.ints, p.ipl); },
            all_levels(), optional_distinct_probes());
        (void)new NativeTest(
            "Int::Distinct::Except::Single",
            "distinct(Model&,const Model::IntExprArgs&,"
            "const IntSet&,IntPropLevel)",
            {3, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                distinct(m, IntExprs(v.ints), IntSet({0}), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) { distinct(home, v.ints, 0, p.ipl); });
        (void)new PredicateTest(
            "Int::Distinct::Except::Several",
            "distinct(Model&,const Model::IntExprArgs&,"
            "const IntSet&,IntPropLevel)",
            {3, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                distinct(m, IntExprs(v.ints), IntSet({0, 2}), p.ipl);
            },
            [](const Assignment& a) {
                for (std::size_t i = 0; i < a.ints.size(); i++)
                    for (std::size_t j = i + 1; j < a.ints.size(); j++)
                        if ((a.ints[i] == a.ints[j]) && (a.ints[i] != 0) && (a.ints[i] != 2))
                            return false;
                return true;
            });
    }

    void
    create_matrix_elements() {
        const IntArgs values{2, 0, 3, 1};
        const IntArgs bits{1, 0, 0, 1};
        (void)new NativeTest(
            "Int::Element::Matrix::Values::Int",
            "element(Model&,const IntArgs&,Model::IntExpr,int,unsigned int,"
            "Model::IntExpr,int,unsigned int,Model::IntExpr,IntPropLevel)",
            {3, 0, 3, 0},
            [values](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, values, v.ints[0], 0, 2, v.ints[1], 0, 2, v.ints[2], p.ipl);
            },
            [values](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, values, v.ints[0], 2, v.ints[1], 2, v.ints[2], p.ipl);
            });
        (void)new NativeTest(
            "Int::Element::Matrix::Values::Offsets",
            "element(Model&,const IntArgs&,Model::IntExpr,int,unsigned int,"
            "Model::IntExpr,int,unsigned int,Model::IntExpr,IntPropLevel)",
            {3, 0, 3, 0},
            [values](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, values, v.ints[0], 1, 2, v.ints[1], -1, 2, v.ints[2], p.ipl);
            },
            [values](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, values, v.ints[0], 1, 2, v.ints[1], -1, 2, v.ints[2], p.ipl);
            });
        (void)new NativeTest(
            "Int::Element::Matrix::Values::Bool",
            "element(Model&,const IntArgs&,Model::IntExpr,int,unsigned int,"
            "Model::IntExpr,int,unsigned int,Model::BoolExpr,IntPropLevel)",
            {2, 0, 2, 1},
            [bits](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, bits, v.ints[0], 0, 2, v.ints[1], 0, 2, v.bools[0], p.ipl);
            },
            [bits](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, bits, v.ints[0], 2, v.ints[1], 2, v.bools[0], p.ipl);
            });
        (void)new NativeTest(
            "Int::Element::Matrix::Variables",
            "element(Model&,const Model::IntExprArgs&,Model::IntExpr,int,"
            "unsigned int,Model::IntExpr,int,unsigned int,Model::IntExpr,"
            "IntPropLevel)",
            {7, 0, 1, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, IntExprs{v.ints[0], v.ints[1], v.ints[2], v.ints[3]}, v.ints[4], 0, 2, v.ints[5], 0, 2,
                        v.ints[6], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, IntVarArgs{v.ints[0], v.ints[1], v.ints[2], v.ints[3]}, v.ints[4], 2, v.ints[5], 2,
                        v.ints[6], p.ipl);
            });
        (void)new NativeTest(
            "Int::Element::Matrix::Booleans",
            "element(Model&,const Model::BoolExprArgs&,Model::IntExpr,int,"
            "unsigned int,Model::IntExpr,int,unsigned int,Model::BoolExpr,"
            "IntPropLevel)",
            {2, 0, 1, 5},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, Gecode::Model::BoolExprArgs{v.bools[0], v.bools[1], v.bools[2], v.bools[3]}, v.ints[0], 0, 2,
                        v.ints[1], 0, 2, v.bools[4], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, BoolVarArgs{v.bools[0], v.bools[1], v.bools[2], v.bools[3]}, v.ints[0], 2, v.ints[1], 2,
                        v.bools[4], p.ipl);
            });
    }

    void
    create_elements() {
        const IntArgs values{2, 0, 3, 1};
        const IntArgs bits{1, 0, 0, 1};
        (void)new NativeTest(
            "Int::Element::Values::Offset::Int",
            "element(Model&,const IntArgs&,const Model::IntExpr&,int,"
            "Model::IntExpr,IntPropLevel)",
            {2, 0, 4, 0},
            [values](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, values, v.ints[0], 1, v.ints[1], p.ipl);
            },
            [values](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, values, v.ints[0], 1, v.ints[1], p.ipl);
            });
        (void)new NativeTest(
            "Int::Element::Values::Offset::Bool",
            "element(Model&,const IntArgs&,const Model::IntExpr&,int,"
            "Model::BoolExpr,IntPropLevel)",
            {1, 0, 4, 1},
            [bits](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, bits, v.ints[0], 1, v.bools[0], p.ipl);
            },
            [bits](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, bits, v.ints[0], 1, v.bools[0], p.ipl);
            });
        (void)new NativeTest(
            "Int::Element::Values::Int",
            "element(Model&,const IntArgs&,const Model::IntExpr&,"
            "Model::IntExpr,IntPropLevel)",
            {2, -1, 3, 0},
            [values](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, values, v.ints[0], v.ints[1], p.ipl);
            },
            [values](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, values, v.ints[0], v.ints[1], p.ipl);
            });
        (void)new NativeTest(
            "Int::Element::Values::Bool",
            "element(Model&,const IntArgs&,const Model::IntExpr&,"
            "Model::BoolExpr,IntPropLevel)",
            {1, -1, 4, 1},
            [bits](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, bits, v.ints[0], v.bools[0], p.ipl);
            },
            [bits](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, bits, v.ints[0], v.bools[0], p.ipl);
            });
        (void)new NativeTest(
            "Int::Element::Variables::Offset::Variable",
            "element(Model&,const Model::IntExprArgs&,"
            "const Model::IntExpr&,int,Model::IntExpr,IntPropLevel)",
            {4, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, IntExprs{v.ints[1], v.ints[2]}, v.ints[0], 1, v.ints[3], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, IntVarArgs{v.ints[1], v.ints[2]}, v.ints[0], 1, v.ints[3], p.ipl);
            });
        (void)new NativeTest(
            "Int::Element::Variables::Offset::Constant",
            "element(Model&,const Model::IntExprArgs&,const Model::IntExpr&,"
            "int,int,IntPropLevel)",
            {3, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, IntExprs{v.ints[1], v.ints[2]}, v.ints[0], 1, 2, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, IntVarArgs{v.ints[1], v.ints[2]}, v.ints[0], 1, 2, p.ipl);
            });
        (void)new NativeTest(
            "Int::Element::Variables::Variable",
            "element(Model&,const Model::IntExprArgs&,"
            "const Model::IntExpr&,Model::IntExpr,IntPropLevel)",
            {4, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, IntExprs{v.ints[1], v.ints[2]}, v.ints[0], v.ints[3], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, IntVarArgs{v.ints[1], v.ints[2]}, v.ints[0], v.ints[3], p.ipl);
            });
        (void)new NativeTest(
            "Int::Element::Variables::Constant",
            "element(Model&,const Model::IntExprArgs&,"
            "const Model::IntExpr&,int,IntPropLevel)",
            {3, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, IntExprs{v.ints[1], v.ints[2]}, v.ints[0], 2, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, IntVarArgs{v.ints[1], v.ints[2]}, v.ints[0], 2, p.ipl);
            });
        (void)new NativeTest(
            "Int::Element::Booleans::Offset::Variable",
            "element(Model&,const Model::BoolExprArgs&,"
            "const Model::IntExpr&,int,Model::BoolExpr,IntPropLevel)",
            {1, 0, 3, 3},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, Gecode::Model::BoolExprArgs{v.bools[0], v.bools[1]}, v.ints[0], 1, v.bools[2], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, BoolVarArgs{v.bools[0], v.bools[1]}, v.ints[0], 1, v.bools[2], p.ipl);
            });
        (void)new NativeTest(
            "Int::Element::Booleans::Offset::Constant",
            "element(Model&,const Model::BoolExprArgs&,const Model::IntExpr&,"
            "int,int,IntPropLevel)",
            {1, 0, 3, 2},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, Gecode::Model::BoolExprArgs(v.bools), v.ints[0], 1, 1, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, v.bools, v.ints[0], 1, 1, p.ipl);
            });
        (void)new NativeTest(
            "Int::Element::Booleans::Variable",
            "element(Model&,const Model::BoolExprArgs&,"
            "const Model::IntExpr&,Model::BoolExpr,IntPropLevel)",
            {1, -1, 2, 3},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, Gecode::Model::BoolExprArgs{v.bools[0], v.bools[1]}, v.ints[0], v.bools[2], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, BoolVarArgs{v.bools[0], v.bools[1]}, v.ints[0], v.bools[2], p.ipl);
            });
        (void)new NativeTest(
            "Int::Element::Booleans::Constant",
            "element(Model&,const Model::BoolExprArgs&,"
            "const Model::IntExpr&,int,IntPropLevel)",
            {1, -1, 2, 2},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                element(m, Gecode::Model::BoolExprArgs(v.bools), v.ints[0], 0, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, v.bools, v.ints[0], 0, p.ipl);
            });
    }
    void
    create_domains() {
        const IntSet values({0, 2, 3});
        (void)new NativeTest(
            "Int::Dom::Plain", "dom(Model&,Model::IntExpr,const IntSet&,IntPropLevel)", {1, -1, 4, 0},
            [values](Gecode::Model& m, const ModelVariables& v, const Posting& p) { dom(m, v.ints[0], values, p.ipl); },
            [values](Space& home, const NativeVariables& v, const Posting& p) { dom(home, v.ints[0], values, p.ipl); });
        (void)new NativeTest(
            "Int::Dom::Reified", "dom(Model&,Model::IntExpr,const IntSet&,Model::Reify,IntPropLevel)",
            {1, -1, 4, 0, Reification::Modes},
            [values](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                dom(m, v.ints[0], values, v.reify(p.mode), p.ipl);
            },
            [values](Space& home, const NativeVariables& v, const Posting& p) {
                dom(home, v.ints[0], values, v.reify(p.mode), p.ipl);
            });
    }

    /// Register the integer semantic tests
    class Create {
    public:
        Create() {
            create_relations();
            create_linears();
            create_distincts();
            create_elements();
            create_matrix_elements();
            create_domains();
        }
    };

    Create create;

}} // namespace Test::Model::Semantic

// STATISTICS: test-model
