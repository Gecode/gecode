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

#include <gecode/model/flatzinc.hh>

namespace Test::Model::Semantic { namespace {

    using namespace Gecode;
    using BoolExpr = Gecode::Model::BoolExpr;
    using BoolExprs = Gecode::Model::BoolExprArgs;
    using OptionalBools = Gecode::Model::OptionalBoolExprArgs;

    /// The binary operations
    const BoolOpType binary_operations[] = {BOT_AND, BOT_OR, BOT_IMP, BOT_EQV, BOT_XOR};
    /// The array operations Model documents
    const BoolOpType array_operations[] = {BOT_AND, BOT_OR, BOT_XOR};

    /// Whether the present values among b0, b1, b2 are ordered by \a irt
    bool
    present_bools_ordered(const Assignment& a, IntRelType irt) {
        bool seen = false;
        int previous = 0;
        for (std::size_t i = 0; i < 3; i++) {
            if (a.bools[i + 3] == 0)
                continue;
            if (seen && !holds(previous, irt, a.bools[i]))
                return false;
            seen = true;
            previous = a.bools[i];
        }
        return true;
    }

    /// Return the Boolean domain {\a v}
    IntSet
    fixed(int v) {
        return IntSet(v, v);
    }

    /// Return the free Boolean domain
    IntSet
    free_bool() {
        return IntSet(0, 1);
    }

    /**
     * Probes for an operation on b0, b1, b2 with result b3: two operands
     * true, the result true, or every operand false
     */
    Propagation
    operation_probes() {
        return {{{{}, {fixed(1), fixed(1)}},
                 {{}, {free_bool(), free_bool(), free_bool(), fixed(1)}},
                 {{}, {fixed(0), fixed(0), fixed(0)}}},
                {}};
    }

    /**
     * Probes for a relation of b0 + b1 + b2 with 2, or with the integer x0
     * over [-1,3]: two terms true, or the first term false; with x0, also
     * x0 fixed to 0 or 3
     */
    Propagation
    sum_probes(bool variable_right) {
        Propagation propagation{{{{}, {fixed(1), fixed(1)}}, {{}, {fixed(0)}}}, {}};
        if (variable_right) {
            propagation.probes.push_back({{IntSet(0, 0)}, {}});
            propagation.probes.push_back({{IntSet(3, 3)}, {}});
        }
        return propagation;
    }

    void
    create_relations() {
        const Shape pair{0, 0, 0, 2};
        const Shape reified_pair{0, 0, 0, 2, Reification::Modes};
        for (IntRelType irt : all_relations()) {
            const std::string r = relation_name(irt);
            (void)new NativeTest(
                "Bool::Rel::Variable::" + r,
                "rel(Model&,Model::BoolExpr,IntRelType,Model::BoolExpr,"
                "IntPropLevel)",
                pair,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, v.bools[0], irt, v.bools[1], p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.bools[0], irt, v.bools[1], p.ipl);
                });
            (void)new NativeTest(
                "Bool::Rel::Variable::Reified::" + r,
                "rel(Model&,Model::BoolExpr,IntRelType,Model::BoolExpr,Model::Reify,"
                "IntPropLevel)",
                reified_pair,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, v.bools[0], irt, v.bools[1], v.reify(p.mode), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.bools[0], irt, v.bools[1], v.reify(p.mode), p.ipl);
                });
            for (int c : {0, 1}) {
                const std::string k = std::to_string(c);
                (void)new NativeTest(
                    std::string("Bool::Rel::Constant::").append(r).append("::").append(k),
                    "rel(Model&,Model::BoolExpr,IntRelType,int,IntPropLevel)", {0, 0, 0, 1},
                    [irt, c](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                        rel(m, v.bools[0], irt, c, p.ipl);
                    },
                    [irt, c](Space& home, const NativeVariables& v, const Posting& p) {
                        rel(home, v.bools[0], irt, c, p.ipl);
                    });
                (void)new NativeTest(
                    std::string("Bool::Rel::Constant::Reified::").append(r).append("::").append(k),
                    "rel(Model&,Model::BoolExpr,IntRelType,int,Model::Reify,IntPropLevel)",
                    {0, 0, 0, 1, Reification::Modes},
                    [irt, c](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                        rel(m, v.bools[0], irt, c, v.reify(p.mode), p.ipl);
                    },
                    [irt, c](Space& home, const NativeVariables& v, const Posting& p) {
                        rel(home, v.bools[0], irt, c, v.reify(p.mode), p.ipl);
                    });
            }
        }
        // Model documents only these relations for Boolean arrays
        for (IntRelType irt : {IRT_LQ, IRT_GQ}) {
            const std::string r = relation_name(irt);
            (void)new NativeTest(
                "Bool::Rel::Array::" + r, "rel(Model&,const Model::BoolExprArgs&,IntRelType,IntPropLevel)",
                {0, 0, 0, 3},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, BoolExprs(v.bools), irt, p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) { rel(home, v.bools, irt, p.ipl); });
        }
        for (IntRelType irt : {IRT_LT, IRT_LQ, IRT_GR, IRT_GQ, IRT_NQ}) {
            const std::string r = relation_name(irt);
            (void)new NativeTest(
                "Bool::Rel::Arrays::" + r,
                "rel(Model&,const Model::BoolExprArgs&,IntRelType,"
                "const Model::BoolExprArgs&,IntPropLevel)",
                {0, 0, 0, 4},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, BoolExprs{v.bools[0], v.bools[1]}, irt, BoolExprs{v.bools[2], v.bools[3]}, p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, BoolVarArgs{v.bools[0], v.bools[1]}, irt, BoolVarArgs{v.bools[2], v.bools[3]}, p.ipl);
                });
        }
        for (IntRelType irt : {IRT_LQ, IRT_GQ})
            (void)new PredicateTest(
                "Bool::Rel::Optional::" + relation_name(irt),
                "rel(Model&,const Model::OptionalBoolExprArgs&,IntRelType,"
                "IntPropLevel)",
                {0, 0, 0, 6},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, OptionalBools{{v.bools[0], v.bools[3]}, {v.bools[1], v.bools[4]}, {v.bools[2], v.bools[5]}},
                        irt, p.ipl);
                },
                [irt](const Assignment& a) { return present_bools_ordered(a, irt); });
    }

    void
    create_operations() {
        for (BoolOpType op : binary_operations) {
            const std::string o = operation_name(op);
            (void)new NativeTest(
                "Bool::Op::Binary::Variable::" + o,
                "rel(Model&,const Model::BoolExpr&,BoolOpType,"
                "const Model::BoolExpr&,const Model::BoolExpr&,"
                "IntPropLevel)",
                {0, 0, 0, 3},
                [op](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, v.bools[0], op, v.bools[1], v.bools[2], p.ipl);
                },
                [op](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.bools[0], op, v.bools[1], v.bools[2], p.ipl);
                },
                all_levels(),
                {{{{}, {fixed(1)}},
                  {{}, {fixed(0)}},
                  {{}, {free_bool(), fixed(1)}},
                  {{}, {free_bool(), free_bool(), fixed(0)}},
                  {{}, {free_bool(), free_bool(), fixed(1)}}},
                 {}});
            for (int c : {0, 1})
                (void)new NativeTest(
                    "Bool::Op::Binary::Constant::" + o + "::" + std::to_string(c),
                    "rel(Model&,const Model::BoolExpr&,BoolOpType,"
                    "const Model::BoolExpr&,int,IntPropLevel)",
                    {0, 0, 0, 2},
                    [op, c](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                        rel(m, v.bools[0], op, v.bools[1], c, p.ipl);
                    },
                    [op, c](Space& home, const NativeVariables& v, const Posting& p) {
                        rel(home, v.bools[0], op, v.bools[1], c, p.ipl);
                    });
        }
        for (BoolOpType op : array_operations) {
            const std::string o = operation_name(op);
            (void)new NativeTest(
                "Bool::Op::Array::Variable::" + o,
                "rel(Model&,BoolOpType,const Model::BoolExprArgs&,"
                "const Model::BoolExpr&,IntPropLevel)",
                {0, 0, 0, 4},
                [op](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, op, BoolExprs{v.bools[0], v.bools[1], v.bools[2]}, v.bools[3], p.ipl);
                },
                [op](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, op, BoolVarArgs{v.bools[0], v.bools[1], v.bools[2]}, v.bools[3], p.ipl);
                },
                all_levels(), operation_probes());
            for (int c : {0, 1})
                (void)new NativeTest(
                    "Bool::Op::Array::Constant::" + o + "::" + std::to_string(c),
                    "rel(Model&,BoolOpType,const Model::BoolExprArgs&,int,"
                    "IntPropLevel)",
                    {0, 0, 0, 3},
                    [op, c](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                        rel(m, op, BoolExprs(v.bools), c, p.ipl);
                    },
                    [op, c](Space& home, const NativeVariables& v, const Posting& p) {
                        rel(home, op, v.bools, c, p.ipl);
                    });
        }
    }

    /// Whether (b0 and b1) or not b2 holds
    bool
    composed_holds(const Assignment& a) {
        return ((a.bools[0] == 1) && (a.bools[1] == 1)) || (a.bools[2] == 0);
    }

    /// Whether (x0 + x1 <= 2) differs from b0
    bool
    mixed_holds(const Assignment& a) {
        return (a.ints[0] + a.ints[1] <= 2) != (a.bools[0] == 1);
    }

    void
    create_expressions() {
        (void)new PredicateTest(
            "Bool::Expr::Composed", "rel(Model&,Model::BoolExpr,const ModelExprPropLevels&)", {0, 0, 0, 3},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, (BoolExpr(v.bools[0]) && v.bools[1]) || !BoolExpr(v.bools[2]), ModelExprPropLevels(p.ipl));
            },
            composed_holds);
        (void)new PredicateTest(
            "Bool::Expr::Composed::Reified", "rel(Model&,Model::BoolExpr,Model::Reify,const ModelExprPropLevels&)",
            {0, 0, 0, 3, Reification::Modes},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, (BoolExpr(v.bools[0]) && v.bools[1]) || !BoolExpr(v.bools[2]), v.reify(p.mode),
                    ModelExprPropLevels(p.ipl));
            },
            composed_holds);
        (void)new PredicateTest(
            "Bool::Expr::Mixed", "rel(Model&,Model::BoolExpr,const ModelExprPropLevels&)", {2, 0, 2, 1},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, BoolExpr(v.ints[0] + v.ints[1] <= 2) != BoolExpr(v.bools[0]), ModelExprPropLevels(p.ipl));
            },
            mixed_holds);
        (void)new PredicateTest(
            "Bool::Expr::Mixed::Reified", "rel(Model&,Model::BoolExpr,Model::Reify,const ModelExprPropLevels&)",
            {2, 0, 2, 1, Reification::Modes},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, BoolExpr(v.ints[0] + v.ints[1] <= 2) != BoolExpr(v.bools[0]), v.reify(p.mode),
                    ModelExprPropLevels(p.ipl));
            },
            mixed_holds);
    }

    void
    create_linears() {
        const IntArgs a{2, -1, 1};
        const Shape terms{0, 0, 0, 3};
        const Shape reified_terms{0, 0, 0, 3, Reification::Modes};
        const Shape terms_and_right{1, -1, 3, 3};
        const Shape reified_terms_and_right{1, -1, 3, 3, Reification::Modes};
        for (IntRelType irt : all_relations()) {
            const std::string r = relation_name(irt);
            (void)new NativeTest(
                "Bool::Linear::Coefficients::Constant::" + r,
                "linear(Model&,const IntArgs&,const Model::BoolExprArgs&,"
                "IntRelType,int,IntPropLevel)",
                terms,
                [a, irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, a, BoolExprs(v.bools), irt, 1, p.ipl);
                },
                [a, irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, a, v.bools, irt, 1, p.ipl);
                },
                all_levels(), sum_probes(false));
            (void)new NativeTest(
                "Bool::Linear::Coefficients::Constant::Reified::" + r,
                "linear(Model&,const IntArgs&,const Model::BoolExprArgs&,"
                "IntRelType,int,Model::Reify,IntPropLevel)",
                reified_terms,
                [a, irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, a, BoolExprs(v.bools), irt, 1, v.reify(p.mode), p.ipl);
                },
                [a, irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, a, v.bools, irt, 1, v.reify(p.mode), p.ipl);
                });
            (void)new NativeTest(
                "Bool::Linear::Coefficients::Variable::" + r,
                "linear(Model&,const IntArgs&,const Model::BoolExprArgs&,"
                "IntRelType,Model::IntExpr,IntPropLevel)",
                terms_and_right,
                [a, irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, a, BoolExprs(v.bools), irt, v.ints[0], p.ipl);
                },
                [a, irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, a, v.bools, irt, v.ints[0], p.ipl);
                },
                all_levels(), sum_probes(true));
            (void)new NativeTest(
                "Bool::Linear::Coefficients::Variable::Reified::" + r,
                "linear(Model&,const IntArgs&,const Model::BoolExprArgs&,"
                "IntRelType,Model::IntExpr,Model::Reify,IntPropLevel)",
                reified_terms_and_right,
                [a, irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, a, BoolExprs(v.bools), irt, v.ints[0], v.reify(p.mode), p.ipl);
                },
                [a, irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, a, v.bools, irt, v.ints[0], v.reify(p.mode), p.ipl);
                });
            (void)new NativeTest(
                "Bool::Linear::Unit::Constant::" + r,
                "linear(Model&,const Model::BoolExprArgs&,IntRelType,int,"
                "IntPropLevel)",
                terms,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, BoolExprs(v.bools), irt, 2, p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, v.bools, irt, 2, p.ipl);
                },
                all_levels(), sum_probes(false));
            (void)new NativeTest(
                "Bool::Linear::Unit::Constant::Reified::" + r,
                "linear(Model&,const Model::BoolExprArgs&,IntRelType,int,Model::Reify,"
                "IntPropLevel)",
                reified_terms,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, BoolExprs(v.bools), irt, 2, v.reify(p.mode), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, v.bools, irt, 2, v.reify(p.mode), p.ipl);
                });
            (void)new NativeTest(
                "Bool::Linear::Unit::Variable::" + r,
                "linear(Model&,const Model::BoolExprArgs&,IntRelType,"
                "Model::IntExpr,IntPropLevel)",
                terms_and_right,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, BoolExprs(v.bools), irt, v.ints[0], p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, v.bools, irt, v.ints[0], p.ipl);
                },
                all_levels(), sum_probes(true));
            (void)new NativeTest(
                "Bool::Linear::Unit::Variable::Reified::" + r,
                "linear(Model&,const Model::BoolExprArgs&,IntRelType,"
                "Model::IntExpr,Model::Reify,IntPropLevel)",
                reified_terms_and_right,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, BoolExprs(v.bools), irt, v.ints[0], v.reify(p.mode), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, v.bools, irt, v.ints[0], v.reify(p.mode), p.ipl);
                });
        }
    }

    /// The FlatZinc connectives with their names
    struct Connective {
        FlatZincBoolConnective connective;
        const char* name;
    };
    const Connective connectives[] = {
        {FlatZincBoolConnective::And, "And"},           {FlatZincBoolConnective::Or, "Or"},
        {FlatZincBoolConnective::Xor, "Xor"},           {FlatZincBoolConnective::LeftImp, "LeftImp"},
        {FlatZincBoolConnective::RightImp, "RightImp"}, {FlatZincBoolConnective::AndImp, "AndImp"},
        {FlatZincBoolConnective::OrImp, "OrImp"},       {FlatZincBoolConnective::XorImp, "XorImp"}};

    /// Whether `r <-> (x connective y)` holds, or `r -> (x op y)` for an implied form
    bool
    connective_holds(FlatZincBoolConnective connective, int x, int y, int r) {
        switch (connective) {
        case FlatZincBoolConnective::And:
            return r == (x & y);
        case FlatZincBoolConnective::Or:
            return r == (x | y);
        case FlatZincBoolConnective::Xor:
            return r == (x ^ y);
        case FlatZincBoolConnective::LeftImp:
            return r == (x | (1 - y));
        case FlatZincBoolConnective::RightImp:
            return r == ((1 - x) | y);
        case FlatZincBoolConnective::AndImp:
            return r == 0 || (x & y) == 1;
        case FlatZincBoolConnective::OrImp:
            return r == 0 || (x | y) == 1;
        case FlatZincBoolConnective::XorImp:
            return r == 0 || (x ^ y) == 1;
        }
        return false;
    }

    /// Return \a b as FlatZinc arguments
    FlatZincBoolArgs
    flatzinc_bools(const std::vector<BoolRef>& b, int first, int n) {
        FlatZincBoolArgs result(n);
        for (int i = 0; i < n; i++)
            result[i] = b[static_cast<std::size_t>(first) + static_cast<std::size_t>(i)];
        return result;
    }

    /// Return the FlatZinc control b[\a i] in \a mode, RM_EQV or RM_IMP
    Gecode::Model::Reify
    control(const ModelVariables& v, int i, ReifyMode mode) {
        return mode == RM_EQV ? eqv(v.bools[static_cast<std::size_t>(i)]) : imp(v.bools[static_cast<std::size_t>(i)]);
    }

    /// Whether `b0 | b1 | !b2 | !b3` holds in \a a
    bool
    clause_holds(const Assignment& a) {
        return a.bools[0] == 1 || a.bools[1] == 1 || a.bools[2] == 0 || a.bools[3] == 0;
    }

    /// Whether \a op over b0, b1, b2 holds in \a a
    bool
    array_holds(BoolOpType op, const Assignment& a) {
        const int sum = a.bools[0] + a.bools[1] + a.bools[2];
        switch (op) {
        case BOT_AND:
            return sum == 3;
        case BOT_OR:
            return sum > 0;
        default:
            return sum % 2 == 1;
        }
    }

    void
    create_flatzinc() {
        for (IntRelType irt : all_relations()) {
            const std::string r = relation_name(irt);
            (void)new NativeTest(
                "Bool::FlatZinc::Rel::" + r,
                "flatzinc_bool_rel(Model&,const FlatZincBool&,IntRelType,const FlatZincBool&,IntPropLevel)",
                {0, 0, 0, 2},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    flatzinc_bool_rel(m, v.bools[0], irt, v.bools[1], p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.bools[0], irt, v.bools[1], p.ipl);
                });
            (void)new NativeTest(
                "Bool::FlatZinc::Rel::Constant::" + r,
                "flatzinc_bool_rel(Model&,const FlatZincBool&,IntRelType,const FlatZincBool&,IntPropLevel)",
                {0, 0, 0, 1},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    flatzinc_bool_rel(m, FlatZincBool::constant(true), irt, v.bools[0], p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, BoolVar(home, 1, 1), irt, v.bools[0], p.ipl);
                });
            (void)new NativeTest(
                "Bool::FlatZinc::Rel::Reified::" + r,
                "flatzinc_bool_rel(Model&,const FlatZincBool&,IntRelType,const "
                "FlatZincBool&,Model::Reify,IntPropLevel)",
                {0, 0, 0, 2, Reification::Modes},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    flatzinc_bool_rel(m, v.bools[0], irt, v.bools[1], v.reify(p.mode), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.bools[0], irt, v.bools[1], v.reify(p.mode), p.ipl);
                });
        }
        (void)new NativeTest(
            "Bool::FlatZinc::Not", "flatzinc_bool_not(Model&,const FlatZincBool&,const FlatZincBool&,IntPropLevel)",
            {0, 0, 0, 2},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                flatzinc_bool_not(m, v.bools[0], v.bools[1], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                rel(home, v.bools[0], IRT_NQ, v.bools[1], p.ipl);
            });
        for (const Connective& c : connectives) {
            const FlatZincBoolConnective connective = c.connective;
            (void)new PredicateTest(
                std::string("Bool::FlatZinc::Connective::") + c.name,
                "flatzinc_bool_connective(Model&,const FlatZincBool&,FlatZincBoolConnective,const FlatZincBool&,"
                "const FlatZincBool&,IntPropLevel)",
                {0, 0, 0, 3},
                [connective](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    flatzinc_bool_connective(m, v.bools[0], connective, v.bools[1], v.bools[2], p.ipl);
                },
                [connective](const Assignment& a) {
                    return connective_holds(connective, a.bools[0], a.bools[1], a.bools[2]);
                });
        }
        // b0, b1 positive, b2, b3 negative
        (void)new NativeTest(
            "Bool::FlatZinc::Clause",
            "flatzinc_bool_clause(Model&,const FlatZincBoolArgs&,const FlatZincBoolArgs&,IntPropLevel)", {0, 0, 0, 4},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                flatzinc_bool_clause(m, flatzinc_bools(v.bools, 0, 2), flatzinc_bools(v.bools, 2, 2), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                clause(home, BOT_OR, v.bool_args(0, 2), v.bool_args(2, 2), 1, p.ipl);
            });
        // b4 the control; RM_RIMP is rejected, so the modes are posted explicitly
        for (ReifyMode mode : {RM_EQV, RM_IMP})
            (void)new PredicateTest(
                std::string("Bool::FlatZinc::Clause::Reified::") + (mode == RM_EQV ? "Eqv" : "Imp"),
                "flatzinc_bool_clause(Model&,const FlatZincBoolArgs&,const "
                "FlatZincBoolArgs&,Model::Reify,IntPropLevel)",
                {0, 0, 0, 5},
                [mode](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    flatzinc_bool_clause(m, flatzinc_bools(v.bools, 0, 2), flatzinc_bools(v.bools, 2, 2),
                                         control(v, 4, mode), p.ipl);
                },
                [mode](const Assignment& a) {
                    return mode == RM_EQV ? clause_holds(a) == (a.bools[4] == 1) : a.bools[4] == 0 || clause_holds(a);
                });
        // b3 the control
        for (BoolOpType op : array_operations)
            (void)new PredicateTest(
                "Bool::FlatZinc::ArrayImp::" + operation_name(op),
                "flatzinc_array_bool_imp(Model&,BoolOpType,const Model::BoolExprArgs&,const FlatZincBool&,"
                "IntPropLevel)",
                {0, 0, 0, 4},
                [op](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    flatzinc_array_bool_imp(m, op, v.bool_args(0, 3), v.bools[3], p.ipl);
                },
                [op](const Assignment& a) { return a.bools[3] == 0 || array_holds(op, a); });
        (void)new NativeTest(
            "Bool::FlatZinc::Bool2Int",
            "flatzinc_bool2int(Model&,const FlatZincBool&,const Model::IntExpr&,IntPropLevel)", {1, -1, 2, 1},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                flatzinc_bool2int(m, v.bools[0], v.ints[0], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                channel(home, v.bools[0], v.ints[0], p.ipl);
            });
        (void)new NativeTest(
            "Bool::FlatZinc::Bool2Int::Constant",
            "flatzinc_bool2int(Model&,const FlatZincBool&,const Model::IntExpr&,IntPropLevel)", {0, 0, 0, 1},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                flatzinc_bool2int(m, v.bools[0], 1, p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting&) { rel(home, v.bools[0], IRT_EQ, 1); });
    }

    /// Register the Boolean semantic tests
    class Create {
    public:
        Create() {
            create_relations();
            create_operations();
            create_expressions();
            create_linears();
            create_flatzinc();
        }
    };

    Create create;

}} // namespace Test::Model::Semantic

// STATISTICS: test-model
