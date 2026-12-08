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

#include <string>
#include <utility>
#include <vector>

#include "test/model/semantic.hh"

#include <gecode/model/flatzinc.hh>

namespace Test::Model::Semantic { namespace {

    using namespace Gecode;
    using IntExprs = Gecode::Model::IntExprArgs;

    /// Which extremum a posting selects
    enum class Extremum {
        Minimum, ///< The least value
        Maximum  ///< The greatest value
    };

    /// Whether \a a is strictly better than \a b for \a kind
    bool
    improves(Extremum kind, int a, int b) {
        return kind == Extremum::Minimum ? a < b : a > b;
    }

    /// Return the \a n values from \a values[\a first]
    std::vector<int>
    slice(const std::vector<int>& values, int first, int n) {
        return std::vector<int>(values.begin() + first, values.begin() + first + n);
    }

    /// Whether \a result is the extremum of the present \a values
    bool
    optional_extremum_holds(const std::vector<int>& values, const std::vector<int>& present, int result,
                            Extremum kind) {
        bool seen = false;
        int best = 0;
        for (std::size_t i = 0; i < values.size(); i++)
            if ((present[i] == 1) && (!seen || improves(kind, values[i], best))) {
                seen = true;
                best = values[i];
            }
        return seen && (result == best);
    }

    /**
     * Whether \a selector minus \a offset is the position of an extremum of
     * the present \a values, and with \a tiebreak the first such position
     */
    bool
    optional_argument_holds(const std::vector<int>& values, const std::vector<int>& present, int selector, int offset,
                            bool tiebreak, Extremum kind) {
        const int n = static_cast<int>(values.size());
        const int position = selector - offset;
        if ((position < 0) || (position >= n) || (present[position] == 0))
            return false;
        const int best = values[position];
        for (int i = 0; i < n; i++)
            if ((present[i] == 1) &&
                (improves(kind, values[i], best) || (tiebreak && (i < position) && (values[i] == best))))
                return false;
        return true;
    }

    std::string
    extremum_name(Extremum kind) {
        return kind == Extremum::Minimum ? "Min" : "Max";
    }

    std::string
    tiebreak_name(bool tiebreak) {
        return tiebreak ? "Tiebreak" : "Any";
    }

    void
    create_unary_arithmetic() {
        (void)new NativeTest(
            "Int::Arith::Abs::Variable", "abs(Model&,Model::IntExpr,Model::IntExpr,IntPropLevel)", {2, -2, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) { abs(m, v.ints[0], v.ints[1], p.ipl); },
            [](Space& home, const NativeVariables& v, const Posting& p) { abs(home, v.ints[0], v.ints[1], p.ipl); });
        (void)new NativeTest(
            "Int::Arith::Abs::Constant", "abs(Model&,Model::IntExpr,Model::IntExpr,IntPropLevel)", {1, -3, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) { abs(m, v.ints[0], 2, p.ipl); },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                abs(home, v.ints[0], IntVar(home, 2, 2), p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::Mult::Variable",
            "mult(Model&,Model::IntExpr,Model::IntExpr,Model::IntExpr,"
            "IntPropLevel)",
            {3, -2, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                mult(m, v.ints[0], v.ints[1], v.ints[2], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                mult(home, v.ints[0], v.ints[1], v.ints[2], p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::Mult::Constant",
            "mult(Model&,Model::IntExpr,Model::IntExpr,Model::IntExpr,"
            "IntPropLevel)",
            {2, -3, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                mult(m, v.ints[0], -2, v.ints[1], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                mult(home, v.ints[0], IntVar(home, -2, -2), v.ints[1], p.ipl);
            });
    }

    void
    create_division() {
        const std::string div_signature = "div(Model&,Model::IntExpr,Model::IntExpr,Model::IntExpr,IntPropLevel)";
        const std::string mod_signature = "mod(Model&,Model::IntExpr,Model::IntExpr,Model::IntExpr,IntPropLevel)";
        (void)new NativeTest(
            "Int::Arith::Div::Variable", div_signature, {3, -3, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                div(m, v.ints[0], v.ints[1], v.ints[2], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                div(home, v.ints[0], v.ints[1], v.ints[2], p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::Div::Constant", div_signature, {2, -4, 4, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                div(m, v.ints[0], -2, v.ints[1], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                div(home, v.ints[0], IntVar(home, -2, -2), v.ints[1], p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::Mod::Variable", mod_signature, {3, -3, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                mod(m, v.ints[0], v.ints[1], v.ints[2], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                mod(home, v.ints[0], v.ints[1], v.ints[2], p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::Mod::Constant", mod_signature, {2, -4, 4, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) { mod(m, 3, v.ints[0], v.ints[1], p.ipl); },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                mod(home, IntVar(home, 3, 3), v.ints[0], v.ints[1], p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::DivMod",
            "divmod(Model&,const Model::IntExpr&,const Model::IntExpr&,"
            "const Model::IntExpr&,const Model::IntExpr&,IntPropLevel)",
            {4, -2, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                divmod(m, v.ints[0], v.ints[1], v.ints[2], v.ints[3], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                divmod(home, v.ints[0], v.ints[1], v.ints[2], v.ints[3], p.ipl);
            });
        // Native divmod rejects repeated variables, so a predicate is the reference.
        (void)new PredicateTest(
            "Int::Arith::DivMod::Shared",
            "divmod(Model&,const Model::IntExpr&,const Model::IntExpr&,"
            "const Model::IntExpr&,const Model::IntExpr&,IntPropLevel)",
            {3, -2, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                divmod(m, v.ints[0], v.ints[0], v.ints[1], v.ints[2], p.ipl);
            },
            [](const Assignment& a) { return a.ints[0] != 0 && a.ints[1] == 1 && a.ints[2] == 0; });
    }

    void
    create_powers() {
        (void)new NativeTest(
            "Int::Arith::Sqr", "sqr(Model&,Model::IntExpr,Model::IntExpr,IntPropLevel)", {2, -3, 5, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) { sqr(m, v.ints[0], v.ints[1], p.ipl); },
            [](Space& home, const NativeVariables& v, const Posting& p) { sqr(home, v.ints[0], v.ints[1], p.ipl); });
        (void)new NativeTest(
            "Int::Arith::Sqr::Constant", "sqr(Model&,Model::IntExpr,Model::IntExpr,IntPropLevel)", {1, -3, 5, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) { sqr(m, -2, v.ints[0], p.ipl); },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                sqr(home, IntVar(home, -2, -2), v.ints[0], p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::Sqrt", "sqrt(Model&,Model::IntExpr,Model::IntExpr,IntPropLevel)", {2, -2, 9, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) { sqrt(m, v.ints[0], v.ints[1], p.ipl); },
            [](Space& home, const NativeVariables& v, const Posting& p) { sqrt(home, v.ints[0], v.ints[1], p.ipl); });
        for (int n : {0, 3}) {
            (void)new NativeTest(
                "Int::Arith::Pow::" + std::to_string(n), "pow(Model&,Model::IntExpr,int,Model::IntExpr,IntPropLevel)",
                {2, -3, 9, 0},
                [n](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    pow(m, v.ints[0], n, v.ints[1], p.ipl);
                },
                [n](Space& home, const NativeVariables& v, const Posting& p) {
                    pow(home, v.ints[0], n, v.ints[1], p.ipl);
                });
        }
        for (int n : {1, 3}) {
            (void)new NativeTest(
                "Int::Arith::NRoot::" + std::to_string(n),
                "nroot(Model&,Model::IntExpr,int,Model::IntExpr,IntPropLevel)", {2, -9, 9, 0},
                [n](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    nroot(m, v.ints[0], n, v.ints[1], p.ipl);
                },
                [n](Space& home, const NativeVariables& v, const Posting& p) {
                    nroot(home, v.ints[0], n, v.ints[1], p.ipl);
                });
        }
    }

    void
    create_factors() {
        (void)new NativeTest(
            "Int::Arith::Gcd",
            "gcd(Model&,const Model::IntExpr&,const Model::IntExpr&,"
            "const Model::IntExpr&,IntPropLevel)",
            {3, -2, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                gcd(m, v.ints[0], v.ints[1], v.ints[2], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                gcd(home, v.ints[0], v.ints[1], v.ints[2], p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::Gcd::Reified",
            "gcd(Model&,const Model::IntExpr&,const Model::IntExpr&,"
            "const Model::IntExpr&,Model::Reify,IntPropLevel)",
            {3, -1, 2, 0, Reification::Modes},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                gcd(m, v.ints[0], v.ints[1], v.ints[2], v.reify(p.mode), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                gcd(home, v.ints[0], v.ints[1], v.ints[2], v.reify(p.mode), p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::Divides",
            "divides(Model&,const Model::IntExpr&,const Model::IntExpr&,Model::Reify,IntPropLevel)",
            {2, -2, 3, 0, Reification::Modes},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                divides(m, v.ints[0], v.ints[1], v.reify(p.mode), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                divides(home, v.ints[0], v.ints[1], v.reify(p.mode), p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::Product",
            "product(Model&,const Model::IntExprArgs&,"
            "const Model::IntExpr&,IntPropLevel)",
            {3, -1, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                product(m, v.int_args(0, 2), v.ints[2], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                product(home, v.int_args(0, 2), v.ints[2], p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::Product::Empty",
            "product(Model&,const Model::IntExprArgs&,"
            "const Model::IntExpr&,IntPropLevel)",
            {1, -1, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                product(m, IntExprs(), v.ints[0], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                product(home, IntVarArgs(), v.ints[0], p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::Product::Reified",
            "product(Model&,const Model::IntExprArgs&,const Model::IntExpr&,"
            "Model::Reify,IntPropLevel)",
            {3, -1, 2, 0, Reification::Modes},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                product(m, v.int_args(0, 2), v.ints[2], v.reify(p.mode), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                product(home, v.int_args(0, 2), v.ints[2], v.reify(p.mode), p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::ProductMod::Constant",
            "product_mod(Model&,const Model::IntExprArgs&,int,"
            "const Model::IntExpr&,IntPropLevel)",
            {3, -2, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                product_mod(m, v.int_args(0, 2), 3, v.ints[2], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                product_mod(home, v.int_args(0, 2), 3, v.ints[2], p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::ProductMod::Constant::Reified",
            "product_mod(Model&,const Model::IntExprArgs&,int,"
            "const Model::IntExpr&,Model::Reify,IntPropLevel)",
            {3, -1, 2, 0, Reification::Modes},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                product_mod(m, v.int_args(0, 2), 2, v.ints[2], v.reify(p.mode), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                product_mod(home, v.int_args(0, 2), 2, v.ints[2], v.reify(p.mode), p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::ProductMod::Variable",
            "product_mod(Model&,const Model::IntExprArgs&,"
            "const Model::IntExpr&,const Model::IntExpr&,IntPropLevel)",
            {4, -1, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                product_mod(m, v.int_args(0, 2), v.ints[2], v.ints[3], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                product_mod(home, v.int_args(0, 2), v.ints[2], v.ints[3], p.ipl);
            });
        (void)new NativeTest(
            "Int::Arith::ProductMod::Variable::Reified",
            "product_mod(Model&,const Model::IntExprArgs&,"
            "const Model::IntExpr&,const Model::IntExpr&,Model::Reify,"
            "IntPropLevel)",
            {4, -1, 2, 0, Reification::Modes},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                product_mod(m, v.int_args(0, 2), v.ints[2], v.ints[3], v.reify(p.mode), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                product_mod(home, v.int_args(0, 2), v.ints[2], v.ints[3], v.reify(p.mode), p.ipl);
            });
    }

    void
    create_extrema() {
        (void)new NativeTest(
            "Int::Extrema::Min::Binary",
            "min(Model&,Model::IntExpr,Model::IntExpr,"
            "const Model::IntExpr&,IntPropLevel)",
            {3, -1, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                min(m, v.ints[0], v.ints[1], v.ints[2], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                min(home, v.ints[0], v.ints[1], v.ints[2], p.ipl);
            });
        (void)new NativeTest(
            "Int::Extrema::Max::Binary",
            "max(Model&,Model::IntExpr,Model::IntExpr,"
            "const Model::IntExpr&,IntPropLevel)",
            {3, -1, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                max(m, v.ints[0], v.ints[1], v.ints[2], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                max(home, v.ints[0], v.ints[1], v.ints[2], p.ipl);
            });
        (void)new NativeTest(
            "Int::Extrema::Min::Array", "min(Model&,const Model::IntExprArgs&,const Model::IntExpr&,IntPropLevel)",
            {4, -1, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                min(m, v.int_args(0, 3), v.ints[3], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                min(home, v.int_args(0, 3), v.ints[3], p.ipl);
            });
        (void)new NativeTest(
            "Int::Extrema::Max::Array", "max(Model&,const Model::IntExprArgs&,const Model::IntExpr&,IntPropLevel)",
            {4, -1, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                max(m, v.int_args(0, 3), v.ints[3], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                max(home, v.int_args(0, 3), v.ints[3], p.ipl);
            });
        (void)new NativeTest(
            "Bool::Extrema::Min", "min(Model&,const Model::BoolExprArgs&,Model::BoolExpr,IntPropLevel)", {0, 0, 0, 4},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                min(m, v.bool_args(0, 3), v.bools[3], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                rel(home, BOT_AND, v.bool_args(0, 3), v.bools[3], p.ipl);
            });
        (void)new NativeTest(
            "Bool::Extrema::Max", "max(Model&,const Model::BoolExprArgs&,Model::BoolExpr,IntPropLevel)", {0, 0, 0, 4},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                max(m, v.bool_args(0, 3), v.bools[3], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                rel(home, BOT_OR, v.bool_args(0, 3), v.bools[3], p.ipl);
            });
        // Three optional entries: values x0..x2 or b0..b2, presences after
        (void)new PredicateTest(
            "Int::Extrema::Min::Optional",
            "min(Model&,const Model::OptionalIntExprArgs&,"
            "const Model::IntExpr&,IntPropLevel)",
            {4, 0, 2, 3},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                min(m, v.optional_int_args(0, 0, 3), v.ints[3], p.ipl);
            },
            [](const Assignment& a) {
                return optional_extremum_holds(slice(a.ints, 0, 3), a.bools, a.ints[3], Extremum::Minimum);
            });
        (void)new PredicateTest(
            "Int::Extrema::Max::Optional",
            "max(Model&,const Model::OptionalIntExprArgs&,"
            "const Model::IntExpr&,IntPropLevel)",
            {4, 0, 2, 3},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                max(m, v.optional_int_args(0, 0, 3), v.ints[3], p.ipl);
            },
            [](const Assignment& a) {
                return optional_extremum_holds(slice(a.ints, 0, 3), a.bools, a.ints[3], Extremum::Maximum);
            });
        (void)new PredicateTest(
            "Bool::Extrema::Min::Optional",
            "min(Model&,const Model::OptionalBoolExprArgs&,"
            "const Model::BoolExpr&,IntPropLevel)",
            {0, 0, 0, 7},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                min(m, v.optional_bool_args(0, 3, 3), v.bools[6], p.ipl);
            },
            [](const Assignment& a) {
                return optional_extremum_holds(slice(a.bools, 0, 3), slice(a.bools, 3, 3), a.bools[6],
                                               Extremum::Minimum);
            });
        (void)new PredicateTest(
            "Bool::Extrema::Max::Optional",
            "max(Model&,const Model::OptionalBoolExprArgs&,"
            "const Model::BoolExpr&,IntPropLevel)",
            {0, 0, 0, 7},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                max(m, v.optional_bool_args(0, 3, 3), v.bools[6], p.ipl);
            },
            [](const Assignment& a) {
                return optional_extremum_holds(slice(a.bools, 0, 3), slice(a.bools, 3, 3), a.bools[6],
                                               Extremum::Maximum);
            });
    }

    /// Post argmin or argmax over \a x in the authoring model
    template <class Args>
    void
    model_argument(Gecode::Model& m, Extremum kind, const Args& x, int offset, const Gecode::Model::IntExpr& y,
                   bool tiebreak, IntPropLevel ipl) {
        if (kind == Extremum::Minimum)
            argmin(m, x, offset, y, tiebreak, ipl);
        else
            argmax(m, x, offset, y, tiebreak, ipl);
    }

    /// Post argmin or argmax over \a x natively
    template <class VarArgs>
    void
    native_argument(Space& home, Extremum kind, const VarArgs& x, int offset, IntVar y, bool tiebreak,
                    IntPropLevel ipl) {
        if (kind == Extremum::Minimum)
            argmin(home, x, offset, y, tiebreak, ipl);
        else
            argmax(home, x, offset, y, tiebreak, ipl);
    }

    /// Return the coverage key of argmin or argmax over \a args
    std::string
    argument_signature(Extremum kind, const std::string& args) {
        return std::string(kind == Extremum::Minimum ? "argmin" : "argmax") + "(Model&,const Model::" + args +
               "&,int,const Model::IntExpr&,bool,"
               "IntPropLevel)";
    }

    /**
     * Register argmin or argmax: the selector has offset 1, so it ranges
     * over one position outside the array at each end
     */
    void
    create_arguments(Extremum kind, bool tiebreak) {
        const std::string name = extremum_name(kind) + "::" + tiebreak_name(tiebreak);
        (void)new NativeTest(
            "Int::Extrema::Arg::" + name, argument_signature(kind, "IntExprArgs"), {4, 0, 3, 0},
            [kind, tiebreak](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                model_argument(m, kind, v.int_args(0, 3), 1, v.ints[3], tiebreak, p.ipl);
            },
            [kind, tiebreak](Space& home, const NativeVariables& v, const Posting& p) {
                native_argument(home, kind, v.int_args(0, 3), 1, v.ints[3], tiebreak, p.ipl);
            });
        (void)new NativeTest(
            "Bool::Extrema::Arg::" + name, argument_signature(kind, "BoolExprArgs"), {1, 0, 4, 3},
            [kind, tiebreak](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                model_argument(m, kind, v.bool_args(0, 3), 1, v.ints[0], tiebreak, p.ipl);
            },
            [kind, tiebreak](Space& home, const NativeVariables& v, const Posting& p) {
                native_argument(home, kind, v.bool_args(0, 3), 1, v.ints[0], tiebreak, p.ipl);
            });
        (void)new PredicateTest(
            "Int::Extrema::Arg::Optional::" + name, argument_signature(kind, "OptionalIntExprArgs"), {4, 0, 3, 3},
            [kind, tiebreak](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                model_argument(m, kind, v.optional_int_args(0, 0, 3), 1, v.ints[3], tiebreak, p.ipl);
            },
            [kind, tiebreak](const Assignment& a) {
                return optional_argument_holds(slice(a.ints, 0, 3), a.bools, a.ints[3], 1, tiebreak, kind);
            });
        (void)new PredicateTest(
            "Bool::Extrema::Arg::Optional::" + name, argument_signature(kind, "OptionalBoolExprArgs"), {1, 0, 4, 6},
            [kind, tiebreak](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                model_argument(m, kind, v.optional_bool_args(0, 3, 3), 1, v.ints[0], tiebreak, p.ipl);
            },
            [kind, tiebreak](const Assignment& a) {
                return optional_argument_holds(slice(a.bools, 0, 3), slice(a.bools, 3, 3), a.ints[0], 1, tiebreak,
                                               kind);
            });
    }

    /**
     * Whether position \a index + \a offset of \a values exists, is
     * present, and holds \a result
     */
    bool
    optional_value_holds(const std::vector<int>& values, const std::vector<int>& present, int offset, int index,
                         int result) {
        const int k = index + offset;
        if ((k < 0) || (std::cmp_greater_equal(k, values.size())))
            return false;
        const std::size_t i = static_cast<std::size_t>(k);
        return (present[i] == 1) && (values[i] == result);
    }

    void
    create_values(int offset) {
        const std::string o = offset < 0 ? "Minus" + std::to_string(-offset) : std::to_string(offset);
        // x0..x2 the values, x3 the index, x4 the result
        (void)new NativeTest(
            "Int::Arith::ArgVal::" + o,
            "argval(Model&,const Model::IntExprArgs&,int,"
            "const Model::IntExpr&,const Model::IntExpr&,IntPropLevel)",
            {5, -1, 2, 0},
            [offset](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                argval(m, v.int_args(0, 3), offset, v.ints[3], v.ints[4], p.ipl);
            },
            [offset](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, v.int_args(0, 3), v.ints[3], offset, v.ints[4], p.ipl);
            });
        // b0..b2 the values, x0 the index, b3 the result
        (void)new NativeTest(
            "Bool::Arith::ArgVal::" + o,
            "argval(Model&,const Model::BoolExprArgs&,int,"
            "const Model::IntExpr&,Model::BoolExpr,IntPropLevel)",
            {1, -1, 2, 4},
            [offset](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                argval(m, v.bool_args(0, 3), offset, v.ints[0], v.bools[3], p.ipl);
            },
            [offset](Space& home, const NativeVariables& v, const Posting& p) {
                element(home, v.bool_args(0, 3), v.ints[0], offset, v.bools[3], p.ipl);
            });
        // x0..x2 present when b0..b2, x3 the index, x4 the result
        (void)new PredicateTest(
            "Int::Arith::ArgVal::Optional::" + o,
            "argval(Model&,const Model::OptionalIntExprArgs&,int,"
            "const Model::IntExpr&,const Model::IntExpr&,IntPropLevel)",
            {5, -1, 2, 3},
            [offset](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                argval(m, v.optional_int_args(0, 0, 3), offset, v.ints[3], v.ints[4], p.ipl);
            },
            [offset](const Assignment& a) {
                return optional_value_holds(slice(a.ints, 0, 3), a.bools, offset, a.ints[3], a.ints[4]);
            });
        // b0..b2 present when b3..b5, x0 the index, b6 the result
        (void)new PredicateTest(
            "Bool::Arith::ArgVal::Optional::" + o,
            "argval(Model&,const Model::OptionalBoolExprArgs&,int,"
            "const Model::IntExpr&,const Model::BoolExpr&,"
            "IntPropLevel)",
            {1, -1, 2, 7},
            [offset](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                argval(m, v.optional_bool_args(0, 3, 3), offset, v.ints[0], v.bools[6], p.ipl);
            },
            [offset](const Assignment& a) {
                return optional_value_holds(slice(a.bools, 0, 3), slice(a.bools, 3, 3), offset, a.ints[0], a.bools[6]);
            });
    }

    void
    create_ites() {
        (void)new NativeTest(
            "Int::Ite",
            "ite(Model&,const Model::BoolExpr&,Model::IntExpr,"
            "Model::IntExpr,Model::IntExpr,IntPropLevel)",
            {3, 0, 2, 1},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                ite(m, v.bools[0], v.ints[0], v.ints[1], v.ints[2], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                ite(home, v.bools[0], v.ints[0], v.ints[1], v.ints[2], p.ipl);
            });
        (void)new NativeTest(
            "Bool::Ite",
            "ite(Model&,const Model::BoolExpr&,const Model::BoolExpr&,"
            "const Model::BoolExpr&,const Model::BoolExpr&,IntPropLevel)",
            {0, 0, 0, 4},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                ite(m, v.bools[0], v.bools[1], v.bools[2], v.bools[3], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                ite(home, v.bools[0], v.bools[1], v.bools[2], v.bools[3], p.ipl);
            });
    }

    /// A FlatZinc arithmetic opcode with its name, shape and native posting
    struct FlatZincArithmetic {
        ModelIntArithmeticOpcode opcode;
        const char* name;
        Shape shape;
        NativePost native;
    };

    /// Post \a coefficients times x0, x1, ... equal to zero natively
    void
    native_zero_sum(Space& home, const NativeVariables& v, const IntArgs& coefficients, IntPropLevel ipl) {
        linear(home, coefficients, v.int_args(0, coefficients.size()), IRT_EQ, 0, ipl);
    }

    /// The FlatZinc arithmetic forms; IntPow and IntNRoot take the constant 2
    std::vector<FlatZincArithmetic>
    flatzinc_arithmetic() {
        using enum ModelIntArithmeticOpcode;
        return {
            {IntAbs,
             "Abs",
             {2, -2, 2, 0},
             [](Space& home, const NativeVariables& v, const Posting& p) { abs(home, v.ints[0], v.ints[1], p.ipl); }},
            {IntPlus,
             "Plus",
             {3, -2, 2, 0},
             [](Space& home, const NativeVariables& v, const Posting& p) {
                 native_zero_sum(home, v, {1, 1, -1}, p.ipl);
             }},
            {IntMinus,
             "Minus",
             {3, -2, 2, 0},
             [](Space& home, const NativeVariables& v, const Posting& p) {
                 native_zero_sum(home, v, {1, -1, -1}, p.ipl);
             }},
            {IntTimes,
             "Times",
             {3, -2, 2, 0},
             [](Space& home, const NativeVariables& v, const Posting& p) {
                 mult(home, v.ints[0], v.ints[1], v.ints[2], p.ipl);
             }},
            {IntDiv,
             "Div",
             {3, -3, 3, 0},
             [](Space& home, const NativeVariables& v, const Posting& p) {
                 div(home, v.ints[0], v.ints[1], v.ints[2], p.ipl);
             }},
            {IntMod,
             "Mod",
             {3, -3, 3, 0},
             [](Space& home, const NativeVariables& v, const Posting& p) {
                 mod(home, v.ints[0], v.ints[1], v.ints[2], p.ipl);
             }},
            {IntNegate,
             "Negate",
             {2, -2, 3, 0},
             [](Space& home, const NativeVariables& v, const Posting& p) { native_zero_sum(home, v, {1, 1}, p.ipl); }},
            {IntPow,
             "Pow",
             {2, -3, 5, 0},
             [](Space& home, const NativeVariables& v, const Posting& p) {
                 pow(home, v.ints[0], 2, v.ints[1], p.ipl);
             }},
            {IntNRoot,
             "NRoot",
             {2, -1, 9, 0},
             [](Space& home, const NativeVariables& v, const Posting& p) {
                 nroot(home, v.ints[0], 2, v.ints[1], p.ipl);
             }},
            {IntSqr,
             "Sqr",
             {2, -3, 5, 0},
             [](Space& home, const NativeVariables& v, const Posting& p) { sqr(home, v.ints[0], v.ints[1], p.ipl); }},
            {IntSqrt,
             "Sqrt",
             {2, -2, 9, 0},
             [](Space& home, const NativeVariables& v, const Posting& p) { sqrt(home, v.ints[0], v.ints[1], p.ipl); }},
        };
    }

    void
    create_flatzinc_arithmetic() {
        for (const FlatZincArithmetic& a : flatzinc_arithmetic()) {
            const ModelIntArithmeticOpcode opcode = a.opcode;
            (void)new NativeTest(
                std::string("Int::Arith::FlatZinc::") + a.name,
                "flatzinc_int_arithmetic(Model&,ModelIntArithmeticOpcode,Model::IntExpr,Model::IntExpr,"
                "Model::IntExpr,IntPropLevel)",
                a.shape,
                [opcode](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    using enum ModelIntArithmeticOpcode;
                    if (opcode == IntPow || opcode == IntNRoot)
                        flatzinc_int_arithmetic(m, opcode, v.ints[0], 2, v.ints[1], p.ipl);
                    else if (model_int_arithmetic_arity(opcode) == 2)
                        flatzinc_int_arithmetic(m, opcode, v.ints[0], v.ints[1], 0, p.ipl);
                    else
                        flatzinc_int_arithmetic(m, opcode, v.ints[0], v.ints[1], v.ints[2], p.ipl);
                },
                a.native);
        }
    }

    /// Register the integer arithmetic and extremum semantic tests
    class Create {
    public:
        Create() {
            create_unary_arithmetic();
            create_division();
            create_powers();
            create_factors();
            create_extrema();
            for (Extremum kind : {Extremum::Minimum, Extremum::Maximum})
                for (bool tiebreak : {true, false})
                    create_arguments(kind, tiebreak);
            for (int offset : {1, -1})
                create_values(offset);
            create_ites();
            create_flatzinc_arithmetic();
        }
    };

    Create create;

}} // namespace Test::Model::Semantic

// STATISTICS: test-model
