/*
 *  Main author:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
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
                "Bool::Rel::Variable::" + r, pair,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, v.bools[0], irt, v.bools[1], p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.bools[0], irt, v.bools[1], p.ipl);
                });
            (void)new NativeTest(
                "Bool::Rel::Variable::Reified::" + r, reified_pair,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, v.bools[0], irt, v.bools[1], v.reify(p.mode), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.bools[0], irt, v.bools[1], v.reify(p.mode), p.ipl);
                });
            for (int c : {0, 1}) {
                const std::string k = std::to_string(c);
                (void)new NativeTest(
                    std::string("Bool::Rel::Constant::").append(r).append("::").append(k), {0, 0, 0, 1},
                    [irt, c](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                        rel(m, v.bools[0], irt, c, p.ipl);
                    },
                    [irt, c](Space& home, const NativeVariables& v, const Posting& p) {
                        rel(home, v.bools[0], irt, c, p.ipl);
                    });
                (void)new NativeTest(
                    std::string("Bool::Rel::Constant::Reified::").append(r).append("::").append(k),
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
                "Bool::Rel::Array::" + r, {0, 0, 0, 3},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, BoolExprs(v.bools), irt, p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) { rel(home, v.bools, irt, p.ipl); });
        }
        for (IntRelType irt : {IRT_LT, IRT_LQ, IRT_GR, IRT_GQ, IRT_NQ}) {
            const std::string r = relation_name(irt);
            (void)new NativeTest(
                "Bool::Rel::Arrays::" + r, {0, 0, 0, 4},
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, BoolExprs{v.bools[0], v.bools[1]}, irt, BoolExprs{v.bools[2], v.bools[3]}, p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, BoolVarArgs{v.bools[0], v.bools[1]}, irt, BoolVarArgs{v.bools[2], v.bools[3]}, p.ipl);
                });
        }
        for (IntRelType irt : {IRT_LQ, IRT_GQ})
            (void)new PredicateTest(
                "Bool::Rel::Optional::" + relation_name(irt), {0, 0, 0, 6},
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
                "Bool::Op::Binary::Variable::" + o, {0, 0, 0, 3},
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
                    "Bool::Op::Binary::Constant::" + o + "::" + std::to_string(c), {0, 0, 0, 2},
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
                "Bool::Op::Array::Variable::" + o, {0, 0, 0, 4},
                [op](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, op, BoolExprs{v.bools[0], v.bools[1], v.bools[2]}, v.bools[3], p.ipl);
                },
                [op](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, op, BoolVarArgs{v.bools[0], v.bools[1], v.bools[2]}, v.bools[3], p.ipl);
                },
                all_levels(), operation_probes());
            for (int c : {0, 1})
                (void)new NativeTest(
                    "Bool::Op::Array::Constant::" + o + "::" + std::to_string(c), {0, 0, 0, 3},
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
            "Bool::Expr::Composed", {0, 0, 0, 3},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, (BoolExpr(v.bools[0]) && v.bools[1]) || !BoolExpr(v.bools[2]), p.ipl);
            },
            composed_holds);
        (void)new PredicateTest(
            "Bool::Expr::Composed::Reified", {0, 0, 0, 3, Reification::Modes},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, (BoolExpr(v.bools[0]) && v.bools[1]) || !BoolExpr(v.bools[2]), v.reify(p.mode), p.ipl);
            },
            composed_holds);
        (void)new PredicateTest(
            "Bool::Expr::Mixed", {2, 0, 2, 1},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, BoolExpr(v.ints[0] + v.ints[1] <= 2) != BoolExpr(v.bools[0]), p.ipl);
            },
            mixed_holds);
        (void)new PredicateTest(
            "Bool::Expr::Mixed::Reified", {2, 0, 2, 1, Reification::Modes},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, BoolExpr(v.ints[0] + v.ints[1] <= 2) != BoolExpr(v.bools[0]), v.reify(p.mode), p.ipl);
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
                "Bool::Linear::Coefficients::Constant::" + r, terms,
                [a, irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, a, BoolExprs(v.bools), irt, 1, p.ipl);
                },
                [a, irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, a, v.bools, irt, 1, p.ipl);
                },
                all_levels(), sum_probes(false));
            (void)new NativeTest(
                "Bool::Linear::Coefficients::Constant::Reified::" + r, reified_terms,
                [a, irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, a, BoolExprs(v.bools), irt, 1, v.reify(p.mode), p.ipl);
                },
                [a, irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, a, v.bools, irt, 1, v.reify(p.mode), p.ipl);
                });
            (void)new NativeTest(
                "Bool::Linear::Coefficients::Variable::" + r, terms_and_right,
                [a, irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, a, BoolExprs(v.bools), irt, v.ints[0], p.ipl);
                },
                [a, irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, a, v.bools, irt, v.ints[0], p.ipl);
                },
                all_levels(), sum_probes(true));
            (void)new NativeTest(
                "Bool::Linear::Coefficients::Variable::Reified::" + r, reified_terms_and_right,
                [a, irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, a, BoolExprs(v.bools), irt, v.ints[0], v.reify(p.mode), p.ipl);
                },
                [a, irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, a, v.bools, irt, v.ints[0], v.reify(p.mode), p.ipl);
                });
            (void)new NativeTest(
                "Bool::Linear::Unit::Constant::" + r, terms,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, BoolExprs(v.bools), irt, 2, p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, v.bools, irt, 2, p.ipl);
                },
                all_levels(), sum_probes(false));
            (void)new NativeTest(
                "Bool::Linear::Unit::Constant::Reified::" + r, reified_terms,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, BoolExprs(v.bools), irt, 2, v.reify(p.mode), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, v.bools, irt, 2, v.reify(p.mode), p.ipl);
                });
            (void)new NativeTest(
                "Bool::Linear::Unit::Variable::" + r, terms_and_right,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, BoolExprs(v.bools), irt, v.ints[0], p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, v.bools, irt, v.ints[0], p.ipl);
                },
                all_levels(), sum_probes(true));
            (void)new NativeTest(
                "Bool::Linear::Unit::Variable::Reified::" + r, reified_terms_and_right,
                [irt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, BoolExprs(v.bools), irt, v.ints[0], v.reify(p.mode), p.ipl);
                },
                [irt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, v.bools, irt, v.ints[0], v.reify(p.mode), p.ipl);
                });
        }
    }

    /// Register the Boolean semantic tests
    class Create {
    public:
        Create() {
            create_relations();
            create_operations();
            create_expressions();
            create_linears();
        }
    };

    Create create;

}} // namespace Test::Model::Semantic

// STATISTICS: test-model
