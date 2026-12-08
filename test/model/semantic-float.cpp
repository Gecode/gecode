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

#ifdef GECODE_HAS_FLOAT_VARS

#include <gecode/minimodel.hh>
#include <gecode/model/flatzinc.hh>

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

namespace Test::Model::Semantic { namespace {

    using namespace Gecode;
    using ::Test::Float::MaybeType;
    using enum ::Test::Float::MaybeType;
    using FloatExprs = Gecode::Model::FloatExprArgs;
    using IntExprs = Gecode::Model::IntExprArgs;
    using OptionalFloats = Gecode::Model::OptionalFloatExprArgs;
    /// Float values or boxes, one per shape float
    using Values = std::vector<FloatVal>;
    /// The three-valued truth of a constraint over float values and the rest of an assignment
    using Evaluation = std::function<MaybeType(const Values&, const Assignment&)>;

    /// Return the shape of \a count floats on the grid [\a min,\a max] with \a step beside further variables
    Shape
    float_shape(int count, double min, double max, double step, int ints = 0, int imin = 0, int imax = 0, int bools = 0,
                Reification reification = Reification::None) {
        return {ints, imin, imax, bools, reification, {}, {count, min, max, step}};
    }

    /// The grid -1, -0.5, ..., 1
    Shape
    grid(int count, int bools = 0, Reification reification = Reification::None) {
        return float_shape(count, -1, 1, 0.5, 0, 0, 0, bools, reification);
    }

    /// The grid 0, 0.5, 1 for arrays, beside \a ints integers over [\a imin,\a imax] and \a bools Booleans
    Shape
    small_grid(int count, int ints = 0, int imin = 0, int imax = 0, int bools = 0) {
        return float_shape(count, 0, 1, 0.5, ints, imin, imax, bools);
    }

    /**
     * The grid 0, 0.5, 1 for three argmin or argmax entries, with a selector
     * over [0,3] and \a bools Booleans. The \a points grid decides ties.
     */
    Shape
    extremum_grid(bool points, int bools) {
        Shape shape = small_grid(3, 1, 0, 3, bools);
        shape.floats.points = points;
        return shape;
    }

    /// Return the float relations
    std::vector<FloatRelType>
    all_float_relations() {
        return {FRT_EQ, FRT_NQ, FRT_LQ, FRT_LT, FRT_GQ, FRT_GR};
    }

    /// Return the name of \a frt without its FRT_ prefix, for test names
    std::string
    float_relation_name(FloatRelType frt) {
        static const char* const names[] = {"EQ", "NQ", "LQ", "LT", "GQ", "GR"};
        return names[std::to_underlying(frt)];
    }

    MaybeType
    cmp(const FloatVal& x, FloatRelType frt, const FloatVal& y) {
        return ::Test::Float::Test::cmp(x, frt, y);
    }

    MaybeType
    eq(const FloatVal& x, const FloatVal& y) {
        return cmp(x, FRT_EQ, y);
    }

    MaybeType
    truth(bool b) {
        return b ? MT_TRUE : MT_FALSE;
    }

    MaybeType
    operator|(MaybeType a, MaybeType b) {
        if (a == MT_TRUE || b == MT_TRUE)
            return MT_TRUE;
        if (a == MT_FALSE && b == MT_FALSE)
            return MT_FALSE;
        return MT_MAYBE;
    }

    MaybeType
    operator!(MaybeType a) {
        switch (a) {
        case MT_TRUE:
            return MT_FALSE;
        case MT_FALSE:
            return MT_TRUE;
        case MT_MAYBE:
            return MT_MAYBE;
        }
        throw std::logic_error("unknown truth value");
    }

    /**
     * Return the box predicate of \a evaluation: a box holds a solution when
     * the constraint holds at its lower corner, and holds none when the
     * constraint fails on the whole box. Other boxes are undecided.
     */
    BoxPredicate
    contained(Evaluation evaluation) {
        return [evaluation = std::move(evaluation)](const Assignment& a) {
            Values corner, boxes;
            for (std::size_t i = 0; i < a.floats.size(); i++) {
                corner.emplace_back(a.floats[i]);
                boxes.push_back(a.box(static_cast<int>(i)));
            }
            if (evaluation(corner, a) == MT_TRUE)
                return MT_TRUE;
            if (evaluation(boxes, a) == MT_FALSE)
                return MT_FALSE;
            return MT_MAYBE;
        };
    }

    /// Whether \a x[0..n-1] are ordered by \a frt
    MaybeType
    monotone(const Values& x, int n, FloatRelType frt) {
        MaybeType result = MT_TRUE;
        for (int i = 1; i < n; i++)
            result = result & cmp(x[i - 1], frt, x[i]);
        return result;
    }

    /// Whether the present values, x[i] present when a.bools[i], are ordered by \a frt
    MaybeType
    present_monotone(const Values& x, const Assignment& a, FloatRelType frt) {
        Values present;
        for (std::size_t i = 0; i < a.bools.size(); i++)
            if (a.bools[i] == 1)
                present.push_back(x[i]);
        return monotone(present, static_cast<int>(present.size()), frt);
    }

    /// Whether \a x[0..n-1] is lexicographically less than \a x[n..2n-1], or equal when \a or_equal
    MaybeType
    lex_less(const Values& x, int n, bool or_equal) {
        MaybeType result = MT_FALSE, prefix = MT_TRUE;
        for (int i = 0; i < n; i++) {
            result = result | (prefix & cmp(x[i], FRT_LT, x[n + i]));
            prefix = prefix & eq(x[i], x[n + i]);
        }
        return or_equal ? result | prefix : result;
    }

    /// Whether lex order \a frt holds between the halves x[0..1] and x[2..3]
    MaybeType
    lex(const Values& x, FloatRelType frt) {
        switch (frt) {
        case FRT_LT:
            return lex_less(x, 2, false);
        case FRT_LQ:
            return lex_less(x, 2, true);
        case FRT_GR:
            return lex_less({x[2], x[3], x[0], x[1]}, 2, false);
        case FRT_GQ:
            return lex_less({x[2], x[3], x[0], x[1]}, 2, true);
        default:
            throw std::logic_error("no lex order");
        }
    }

    /// Whether \a z equals one of the present values: \a x[i] present unless \a present says otherwise
    MaybeType
    some_equal(const Values& x, const FloatVal& z, const std::vector<int>& present = {}) {
        MaybeType result = MT_FALSE;
        for (std::size_t i = 0; i < x.size(); i++)
            if (present.empty() || present[i] == 1)
                result = result | eq(x[i], z);
        return result;
    }

    /// Whether x[selected] is the minimum (or maximum) of the present values, earliest on ties when \a tiebreak
    MaybeType
    extremum_at(const Values& x, const std::vector<int>& present, int selected, bool minimum, bool tiebreak) {
        if (present[static_cast<std::size_t>(selected)] == 0)
            return MT_FALSE;
        const FloatRelType weak = minimum ? FRT_LQ : FRT_GQ, strict = minimum ? FRT_LT : FRT_GR;
        MaybeType result = MT_TRUE;
        for (int i = 0; std::cmp_less(i, x.size()); i++)
            if (present[static_cast<std::size_t>(i)] == 1)
                result = result & cmp(x[selected], tiebreak && i < selected ? strict : weak, x[i]);
        return result;
    }

    /// Whether some value is present
    bool
    any_present(const std::vector<int>& present) {
        return std::ranges::any_of(present, [](int p) { return p == 1; });
    }

    /// Whether \a z is the minimum (or maximum) of the present values
    MaybeType
    present_extremum(const Values& x, const std::vector<int>& present, const FloatVal& z, bool minimum) {
        MaybeType result = MT_FALSE;
        for (std::size_t i = 0; i < x.size(); i++)
            if (present[i] == 1)
                result = result | (eq(z, x[i]) & extremum_at(x, present, static_cast<int>(i), minimum, false));
        return result;
    }

    /// Return the first \a n values
    Values
    first(const Values& x, int n) {
        return {x.begin(), x.begin() + n};
    }

    /// Whether \a y = x[0..1] sorted, where y = x[2..3]
    MaybeType
    sorted_holds(const Values& x) {
        const MaybeType ordered = cmp(x[2], FRT_LQ, x[3]);
        return ordered & ((eq(x[2], x[0]) & eq(x[3], x[1])) | (eq(x[2], x[1]) & eq(x[3], x[0])));
    }

    /// Whether the integers are a stable sorting permutation of the values, numbered from \a offset
    MaybeType
    arg_sort_holds(const Values& x, const Assignment& a, int offset) {
        std::vector<int> positions(a.ints);
        for (int& p : positions)
            p -= offset;
        std::vector<int> sorted_positions(positions);
        std::ranges::sort(sorted_positions);
        std::vector<int> identity(positions.size());
        for (std::size_t i = 0; i < identity.size(); i++)
            identity[i] = static_cast<int>(i);
        if (sorted_positions != identity)
            return MT_FALSE;
        MaybeType result = MT_TRUE;
        for (std::size_t i = 1; i < positions.size(); i++) {
            const FloatVal& previous = x[static_cast<std::size_t>(positions[i - 1])];
            const FloatVal& next = x[static_cast<std::size_t>(positions[i])];
            result =
                result & cmp(previous, FRT_LQ, next) & (!eq(previous, next) | truth(positions[i - 1] < positions[i]));
        }
        return result;
    }

    /// The index of the first true control among a.bools[0..n-1], or n
    int
    first_true(const Assignment& a, int n) {
        for (int i = 0; i < n; i++)
            if (a.bools[static_cast<std::size_t>(i)] == 1)
                return i;
        return n;
    }

    /// Whether \a y lies on the segment from (\a x0,\a y0) to (\a x1,\a y1), \a x0 < \a x1
    MaybeType
    on_segment(const FloatVal& x, const FloatVal& y, double x0, double y0, double x1, double y1) {
        const FloatVal line = FloatVal(y0) + (x - FloatVal(x0)) * ((FloatVal(y1) - FloatVal(y0)) / (FloatVal(x1) - x0));
        return cmp(x, FRT_GQ, x0) & cmp(x, FRT_LQ, x1) & eq(y, line);
    }

    /// Whether the activation \a type of 2x - 0.5 is y, for x = x[0] and y = x[1]
    MaybeType
    neuron_holds(const Values& x, ModelNeuronType type) {
        const FloatVal z = FloatVal(2) * x[0] - FloatVal(0.5);
        switch (type) {
        case ModelNeuronType::Linear:
            return eq(x[1], z);
        case ModelNeuronType::Relu:
            return (cmp(z, FRT_GQ, 0) & eq(x[1], z)) | (cmp(z, FRT_LQ, 0) & eq(x[1], 0));
        case ModelNeuronType::Step:
            return (cmp(z, FRT_GQ, 0) & eq(x[1], 1)) | (cmp(z, FRT_LT, 0) & eq(x[1], 0));
        default:
            throw std::logic_error("untested neuron type");
        }
    }

    /// Return the name of \a type, for test names
    std::string
    neuron_name(ModelNeuronType type) {
        switch (type) {
        case ModelNeuronType::Relu:
            return "Relu";
        case ModelNeuronType::Step:
            return "Step";
        case ModelNeuronType::Linear:
            return "Linear";
        case ModelNeuronType::Softplus:
            return "Softplus";
        }
        throw std::logic_error("unknown neuron type");
    }

    /// Return n optional floats: values from floats[first], presences from bools[presence]
    OptionalFloats
    optional_floats(const ModelVariables& v, int first, int presence, int n) {
        OptionalFloats args(n);
        for (int i = 0; i < n; i++)
            args[i] = {v.floats[static_cast<std::size_t>(first) + static_cast<std::size_t>(i)],
                       v.bools[static_cast<std::size_t>(presence) + static_cast<std::size_t>(i)]};
        return args;
    }

    /// Return a.bools[first..first+n-1]
    std::vector<int>
    bools_of(const Assignment& a, int first, int n) {
        return {a.bools.begin() + first, a.bools.begin() + first + n};
    }

    void
    create_relations() {
        for (FloatRelType frt : all_float_relations()) {
            const std::string r = float_relation_name(frt);
            (void)new NativeTest(
                "Float::Rel::Variable::" + r, grid(2),
                [frt](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    rel(m, v.floats[0], frt, v.floats[1]);
                },
                [frt](Space& home, const NativeVariables& v, const Posting&) {
                    rel(home, v.floats[0], frt, v.floats[1]);
                },
                default_level());
            (void)new NativeTest(
                "Float::Rel::Variable::Reified::" + r, grid(2, 0, Reification::Modes),
                [frt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, v.floats[0], frt, v.floats[1], v.reify(p.mode));
                },
                [frt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.floats[0], frt, v.floats[1], v.reify(p.mode));
                },
                default_level());
            (void)new NativeTest(
                "Float::Rel::Constant::" + r, grid(1),
                [frt](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    rel(m, v.floats[0], frt, FloatVal(0.5));
                },
                [frt](Space& home, const NativeVariables& v, const Posting&) {
                    rel(home, v.floats[0], frt, FloatVal(0.5));
                },
                default_level());
            (void)new NativeTest(
                "Float::Rel::Constant::Reified::" + r, grid(1, 0, Reification::Modes),
                [frt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    rel(m, v.floats[0], frt, FloatVal(0.5), v.reify(p.mode));
                },
                [frt](Space& home, const NativeVariables& v, const Posting& p) {
                    rel(home, v.floats[0], frt, FloatVal(0.5), v.reify(p.mode));
                },
                default_level());
            const FloatValArgs a{1, -0.5};
            (void)new NativeTest(
                "Float::Linear::" + r, grid(2),
                [a, frt](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    linear(m, a, v.float_args(0, 2), frt, FloatVal(0.25));
                },
                [a, frt](Space& home, const NativeVariables& v, const Posting&) {
                    linear(home, a, v.floats, frt, FloatVal(0.25));
                },
                default_level());
            (void)new NativeTest(
                "Float::Linear::Reified::" + r, grid(2, 0, Reification::Modes),
                [a, frt](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    linear(m, a, v.float_args(0, 2), frt, FloatVal(0.25), v.reify(p.mode));
                },
                [a, frt](Space& home, const NativeVariables& v, const Posting& p) {
                    linear(home, a, v.floats, frt, FloatVal(0.25), v.reify(p.mode));
                },
                default_level());
        }
        for (FloatRelType frt : {FRT_LQ, FRT_LT, FRT_GQ, FRT_GR}) {
            const std::string r = float_relation_name(frt);
            (void)new PredicateTest(
                "Float::Rel::Order::" + r, small_grid(3),
                [frt](Gecode::Model& m, const ModelVariables& v, const Posting&) { rel(m, v.float_args(0, 3), frt); },
                contained([frt](const Values& x, const Assignment&) { return monotone(x, 3, frt); }));
            (void)new PredicateTest(
                "Float::Rel::Order::Optional::" + r, small_grid(3, 0, 0, 0, 3),
                [frt](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    rel(m, optional_floats(v, 0, 0, 3), frt);
                },
                contained([frt](const Values& x, const Assignment& a) { return present_monotone(x, a, frt); }));
            (void)new PredicateTest(
                "Float::Rel::Lex::" + r, small_grid(4),
                [frt](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    rel(m, v.float_args(0, 2), frt, v.float_args(2, 2));
                },
                contained([frt](const Values& x, const Assignment&) { return lex(x, frt); }));
        }
    }

    void
    create_expressions() {
        (void)new NativeTest(
            "Float::Expr::Dom::Interval", grid(1),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                rel(m, dom(v.floats[0], FloatVal(-0.5, 0.5)));
            },
            [](Space& home, const NativeVariables& v, const Posting&) { dom(home, v.floats[0], FloatVal(-0.5, 0.5)); },
            default_level());
        (void)new NativeTest(
            "Float::Expr::Dom::Interval::Reified", grid(1, 0, Reification::Modes),
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, dom(v.floats[0], FloatVal(-0.5, 0.5)), v.reify(p.mode));
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                dom(home, v.floats[0], FloatVal(-0.5, 0.5), v.reify(p.mode));
            },
            default_level());
        (void)new NativeTest(
            "Float::Expr::Dom::Bounds", grid(1),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { rel(m, dom(v.floats[0], 0.0, 1.0)); },
            [](Space& home, const NativeVariables& v, const Posting&) { dom(home, v.floats[0], 0.0, 1.0); },
            default_level());
        (void)new NativeTest(
            "Float::Expr::Dom::Bounds::Reified", grid(1, 0, Reification::Modes),
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, dom(v.floats[0], 0.0, 1.0), v.reify(p.mode));
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                dom(home, v.floats[0], 0.0, 1.0, v.reify(p.mode));
            },
            default_level());
        (void)new NativeTest(
            "Float::Expr::Linear", grid(3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                rel(m, Gecode::Model::FloatExpr(v.floats[0]) + v.floats[1] == v.floats[2]);
            },
            [](Space& home, const NativeVariables& v, const Posting&) {
                linear(home, FloatValArgs{1, 1, -1}, v.floats, FRT_EQ, 0);
            },
            default_level());
        (void)new NativeTest(
            "Float::Expr::Product", grid(3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                rel(m, Gecode::Model::FloatExpr(v.floats[0]) * v.floats[1] <= v.floats[2] - FloatVal(0.5));
            },
            [](Space& home, const NativeVariables& v, const Posting&) {
                rel(home, v.floats[0] * v.floats[1] <= v.floats[2] - 0.5);
            },
            default_level());
        (void)new NativeTest(
            "Float::Expr::Linear::Reified", grid(3, 0, Reification::Modes),
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                rel(m, Gecode::Model::FloatExpr(v.floats[0]) + v.floats[1] <= v.floats[2], v.reify(p.mode));
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                linear(home, FloatValArgs{1, 1, -1}, v.floats, FRT_LQ, 0, v.reify(p.mode));
            },
            default_level());
        (void)new NativeTest(
            "Float::Channel", float_shape(1, -1, 2, 0.5, 1, -1, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { channel(m, v.ints[0], v.floats[0]); },
            [](Space& home, const NativeVariables& v, const Posting&) { channel(home, v.floats[0], v.ints[0]); },
            default_level());
        (void)new NativeTest(
            "Float::Ite", grid(3, 1),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                ite(m, v.bools[0], v.floats[0], v.floats[1], v.floats[2]);
            },
            [](Space& home, const NativeVariables& v, const Posting&) {
                ite(home, v.bools[0], v.floats[0], v.floats[1], v.floats[2]);
            },
            default_level());
    }

    /// A native binary float function such as mult
    using NativeBinary = void (*)(Home, FloatVar, FloatVar, FloatVar);
    /// A Model binary float function such as mult
    using ModelBinary = void (*)(Gecode::Model&, const Gecode::Model::FloatExpr&, const Gecode::Model::FloatExpr&,
                                 const Gecode::Model::FloatExpr&);
    /// A native unary float function such as abs
    using NativeUnary = void (*)(Home, FloatVar, FloatVar);
    /// A Model unary float function such as abs
    using ModelUnary = void (*)(Gecode::Model&, const Gecode::Model::FloatExpr&, const Gecode::Model::FloatExpr&);

    /// Register the binary function \a name against its native counterpart
    void
    binary(const std::string& name, ModelBinary model, NativeBinary native) {
        (void)new NativeTest(
            "Float::Arithmetic::" + name, grid(3),
            [model](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                model(m, v.floats[0], v.floats[1], v.floats[2]);
            },
            [native](Space& home, const NativeVariables& v, const Posting&) {
                native(home, v.floats[0], v.floats[1], v.floats[2]);
            },
            default_level());
    }

    /// Register the unary function \a name over \a shape against its native counterpart
    void
    unary(const std::string& name, const Shape& shape, ModelUnary model, NativeUnary native) {
        (void)new NativeTest(
            "Float::Arithmetic::" + name, shape,
            [model](Gecode::Model& m, const ModelVariables& v, const Posting&) { model(m, v.floats[0], v.floats[1]); },
            [native](Space& home, const NativeVariables& v, const Posting&) { native(home, v.floats[0], v.floats[1]); },
            default_level());
    }

    void
    create_arithmetic() {
        binary("Mult", mult, mult);
        binary("Div", div, div);
        binary("Min", min, min);
        binary("Max", max, max);
        unary("Abs", grid(2), abs, abs);
        unary("Sqr", grid(2), sqr, sqr);
        unary("Sqrt", float_shape(2, -0.5, 2, 0.25), sqrt, sqrt);
        for (int n : {2, 3}) {
            const std::string e = std::to_string(n);
            (void)new NativeTest(
                "Float::Arithmetic::Pow::" + e, grid(2),
                [n](Gecode::Model& m, const ModelVariables& v, const Posting&) { pow(m, v.floats[0], n, v.floats[1]); },
                [n](Space& home, const NativeVariables& v, const Posting&) { pow(home, v.floats[0], n, v.floats[1]); },
                default_level());
            (void)new NativeTest(
                "Float::Arithmetic::NRoot::" + e, float_shape(2, -1, 2, 0.25),
                [n](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    nroot(m, v.floats[0], n, v.floats[1]);
                },
                [n](Space& home, const NativeVariables& v, const Posting&) {
                    nroot(home, v.floats[0], n, v.floats[1]);
                },
                default_level());
        }
        (void)new NativeTest(
            "Float::Arithmetic::Min::Array", grid(3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { min(m, v.float_args(0, 2), v.floats[2]); },
            [](Space& home, const NativeVariables& v, const Posting&) { min(home, v.float_args(0, 2), v.floats[2]); },
            default_level());
        (void)new NativeTest(
            "Float::Arithmetic::Max::Array", grid(3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { max(m, v.float_args(0, 2), v.floats[2]); },
            [](Space& home, const NativeVariables& v, const Posting&) { max(home, v.float_args(0, 2), v.floats[2]); },
            default_level());
#ifdef GECODE_HAS_MPFR
        const Shape wide = float_shape(2, -1, 2, 0.5);
        unary("Exp", wide, exp, exp);
        unary("Log", wide, log, log);
        unary("ASin", wide, asin, asin);
        unary("Sin", wide, sin, sin);
        unary("ACos", wide, acos, acos);
        unary("Cos", wide, cos, cos);
        unary("ATan", wide, atan, atan);
        unary("Tan", wide, tan, tan);
        for (double base : {2.0, 10.0}) {
            const std::string b = base == 2.0 ? "2" : "10";
            (void)new NativeTest(
                "Float::Arithmetic::Log::Base::" + b, wide,
                [base](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    log(m, base, v.floats[0], v.floats[1]);
                },
                [base](Space& home, const NativeVariables& v, const Posting&) {
                    log(home, base, v.floats[0], v.floats[1]);
                },
                default_level());
            (void)new NativeTest(
                "Float::Arithmetic::Pow::Base::" + b, wide,
                [base](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    pow(m, base, v.floats[0], v.floats[1]);
                },
                [base](Space& home, const NativeVariables& v, const Posting&) {
                    pow(home, base, v.floats[0], v.floats[1]);
                },
                default_level());
        }
        (void)new NativeTest(
            "Float::Arithmetic::Log10", wide,
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { log10(m, v.floats[0], v.floats[1]); },
            [](Space& home, const NativeVariables& v, const Posting&) { log(home, 10.0, v.floats[0], v.floats[1]); },
            default_level());
        (void)new NativeTest(
            "Float::Arithmetic::Log2", wide,
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) { log2(m, v.floats[0], v.floats[1]); },
            [](Space& home, const NativeVariables& v, const Posting&) { log(home, 2.0, v.floats[0], v.floats[1]); },
            default_level());
#endif
    }

    void
    create_elements() {
        const FloatValArgs values{0.5, -1, 0};
        for (int offset : {0, 1}) {
            const std::string o = offset == 0 ? "" : "::Offset";
            (void)new PredicateTest(
                "Float::Element::Constant" + o, float_shape(1, -1, 1, 0.5, 1, -1, 4),
                [values, offset](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    if (offset == 0)
                        element(m, values, v.ints[0], v.floats[0]);
                    else
                        element(m, values, v.ints[0], offset, v.floats[0]);
                },
                contained([values, offset](const Values& x, const Assignment& a) {
                    const int i = a.ints[0] - offset;
                    return i >= 0 && i < values.size() ? eq(x[0], values[i]) : MT_FALSE;
                }));
            (void)new PredicateTest(
                "Float::Element::Variable" + o, small_grid(3, 1, -1, 2),
                [offset](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    if (offset == 0)
                        element(m, v.float_args(0, 2), v.ints[0], v.floats[2]);
                    else
                        element(m, v.float_args(0, 2), v.ints[0], offset, v.floats[2]);
                },
                contained([offset](const Values& x, const Assignment& a) {
                    const int i = a.ints[0] - offset;
                    return i >= 0 && i < 2 ? eq(x[2], x[static_cast<std::size_t>(i)]) : MT_FALSE;
                }));
        }
        (void)new PredicateTest(
            "Float::Element::Optional", small_grid(3, 1, 0, 3, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                element(m, optional_floats(v, 0, 0, 2), v.ints[0], 1, v.floats[2]);
            },
            contained([](const Values& x, const Assignment& a) {
                const int i = a.ints[0] - 1;
                return i >= 0 && i < 2 && a.bools[static_cast<std::size_t>(i)] == 1
                           ? eq(x[2], x[static_cast<std::size_t>(i)])
                           : MT_FALSE;
            }));
        const FloatValArgs members{0.5, -1};
        (void)new PredicateTest(
            "Float::Member::Constant", grid(1),
            [members](Gecode::Model& m, const ModelVariables& v, const Posting&) { member(m, members, v.floats[0]); },
            contained([](const Values& x, const Assignment&) { return some_equal({0.5, -1}, x[0]); }));
        (void)new PredicateTest(
            "Float::Member::Variable", small_grid(3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                member(m, v.float_args(0, 2), v.floats[2]);
            },
            contained([](const Values& x, const Assignment&) { return some_equal(first(x, 2), x[2]); }));
        (void)new PredicateTest(
            "Float::Member::Optional", small_grid(3, 0, 0, 0, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                member(m, optional_floats(v, 0, 0, 2), v.floats[2]);
            },
            contained([](const Values& x, const Assignment& a) { return some_equal(first(x, 2), x[2], a.bools); }));
    }

    void
    create_sorting() {
        (void)new PredicateTest(
            "Float::Sorted", small_grid(4),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                sorted(m, v.float_args(0, 2), v.float_args(2, 2));
            },
            contained([](const Values& x, const Assignment&) { return sorted_holds(x); }));
        (void)new PredicateTest(
            "Float::ArgSort", small_grid(3, 3, 0, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                arg_sort(m, v.float_args(0, 3), IntExprs(v.ints));
            },
            contained([](const Values& x, const Assignment& a) { return arg_sort_holds(x, a, 0); }));
        (void)new PredicateTest(
            "Float::ArgSort::Offset", small_grid(2, 2, 0, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                arg_sort(m, 1, v.float_args(0, 2), IntExprs(v.ints));
            },
            contained([](const Values& x, const Assignment& a) { return arg_sort_holds(x, a, 1); }));
    }

    void
    create_extrema() {
        for (bool minimum : {true, false}) {
            const std::string name = minimum ? "Min" : "Max";
            (void)new PredicateTest(
                "Float::Extremum::Optional::" + name, small_grid(3, 0, 0, 0, 2),
                [minimum](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    if (minimum)
                        min(m, optional_floats(v, 0, 0, 2), v.floats[2]);
                    else
                        max(m, optional_floats(v, 0, 0, 2), v.floats[2]);
                },
                contained([minimum](const Values& x, const Assignment& a) {
                    return present_extremum(first(x, 2), a.bools, x[2], minimum);
                }));
            for (bool tiebreak : {true, false})
                for (bool points : {false, true}) {
                    const std::string t = std::string(tiebreak ? "" : "::AnyTie") + (points ? "::Points" : "");
                    (void)new PredicateTest(
                        std::format("Float::ArgExtremum::{}{}", name, t), extremum_grid(points, 0),
                        [minimum, tiebreak](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                            if (minimum)
                                argmin(m, v.float_args(0, 3), 1, v.ints[0], tiebreak);
                            else
                                argmax(m, v.float_args(0, 3), 1, v.ints[0], tiebreak);
                        },
                        contained([minimum, tiebreak](const Values& x, const Assignment& a) {
                            const int i = a.ints[0] - 1;
                            return i >= 0 && i < 3 ? extremum_at(x, {1, 1, 1}, i, minimum, tiebreak) : MT_FALSE;
                        }));
                    (void)new PredicateTest(
                        std::format("Float::ArgExtremum::Optional::{}{}", name, t), extremum_grid(points, 3),
                        [minimum, tiebreak](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                            if (minimum)
                                argmin(m, optional_floats(v, 0, 0, 3), 1, v.ints[0], tiebreak);
                            else
                                argmax(m, optional_floats(v, 0, 0, 3), 1, v.ints[0], tiebreak);
                        },
                        contained([minimum, tiebreak](const Values& x, const Assignment& a) {
                            const int i = a.ints[0] - 1;
                            if (!any_present(a.bools))
                                return truth(i == 0);
                            return i >= 0 && i < 3 ? extremum_at(x, a.bools, i, minimum, tiebreak) : MT_FALSE;
                        }));
                    (void)new PredicateTest(
                        std::format("Float::ArgExtremum::Optional::Weak::{}{}", name, t), extremum_grid(points, 4),
                        [minimum, tiebreak](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                            const Gecode::Model::OptionalIntExpr result{v.ints[0], v.bools[3]};
                            if (minimum)
                                argmin(m, optional_floats(v, 0, 0, 3), 1, result, tiebreak);
                            else
                                argmax(m, optional_floats(v, 0, 0, 3), 1, result, tiebreak);
                        },
                        contained([minimum, tiebreak](const Values& x, const Assignment& a) {
                            const int i = a.ints[0] - 1;
                            const std::vector<int> present = bools_of(a, 0, 3);
                            if (!any_present(present))
                                return truth(a.bools[3] == 0);
                            return a.bools[3] == 1 && i >= 0 && i < 3 ? extremum_at(x, present, i, minimum, tiebreak)
                                                                      : MT_FALSE;
                        }));
                }
        }
    }

    void
    create_conditionals() {
        (void)new PredicateTest(
            "Float::Ite::Constant", grid(1, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                ite(m, v.bool_args(0, 2), FloatValArgs{0.5, -1}, v.floats[0]);
            },
            contained([](const Values& x, const Assignment& a) {
                const Values values{0.5, -1};
                const int i = first_true(a, 2);
                return i < 2 ? eq(x[0], values[static_cast<std::size_t>(i)]) : MT_TRUE;
            }));
        (void)new PredicateTest(
            "Float::Ite::Variable", small_grid(3, 0, 0, 0, 2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                ite(m, v.bool_args(0, 2), v.float_args(0, 2), v.floats[2]);
            },
            contained([](const Values& x, const Assignment& a) {
                const int i = first_true(a, 2);
                return i < 2 ? eq(x[2], x[static_cast<std::size_t>(i)]) : MT_TRUE;
            }));
        (void)new PredicateTest(
            "Float::Ite::Optional::Constant", grid(1, 3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                ite(m, v.bool_args(0, 2),
                    Gecode::Model::OptionalFloatValArgs{{FloatVal(0.5), true}, {FloatVal(0), false}},
                    Gecode::Model::OptionalFloatExpr{v.floats[0], v.bools[2]});
            },
            contained([](const Values& x, const Assignment& a) {
                switch (first_true(a, 2)) {
                case 0:
                    return a.bools[2] == 1 ? eq(x[0], 0.5) : MT_FALSE;
                case 1:
                    return truth(a.bools[2] == 0);
                default:
                    return MT_TRUE;
                }
            }));
        (void)new PredicateTest(
            "Float::Ite::Optional::Variable", small_grid(3, 0, 0, 0, 5),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                ite(m, v.bool_args(0, 2), optional_floats(v, 0, 2, 2),
                    Gecode::Model::OptionalFloatExpr{v.floats[2], v.bools[4]});
            },
            contained([](const Values& x, const Assignment& a) {
                const int i = first_true(a, 2);
                if (i == 2)
                    return MT_TRUE;
                const int present = a.bools[static_cast<std::size_t>(i) + 2];
                if (a.bools[4] != present)
                    return MT_FALSE;
                return present == 1 ? eq(x[2], x[static_cast<std::size_t>(i)]) : MT_TRUE;
            }));
    }

    void
    create_piecewise() {
        (void)new PredicateTest(
            "Float::PiecewiseLinear", grid(2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                piecewise_linear(m, v.floats[0], v.floats[1], FloatValArgs{-1, 0, 1}, FloatValArgs{0, 1, 0});
            },
            contained([](const Values& x, const Assignment&) {
                return on_segment(x[0], x[1], -1, 0, 0, 1) | on_segment(x[0], x[1], 0, 1, 1, 0);
            }));
        (void)new PredicateTest(
            "Float::PiecewiseLinear::NonContinuous", grid(2),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                piecewise_linear_non_continuous(m, v.floats[0], v.floats[1], FloatValArgs{-1, 0.5}, FloatValArgs{0, 1},
                                                FloatValArgs{0, 1}, FloatValArgs{1, 0});
            },
            contained([](const Values& x, const Assignment&) {
                return on_segment(x[0], x[1], -1, 0, 0, 1) | on_segment(x[0], x[1], 0.5, 1, 1, 0);
            }));
        for (ModelNeuronType type : {ModelNeuronType::Relu, ModelNeuronType::Linear, ModelNeuronType::Step})
            (void)new PredicateTest(
                "Float::NeuralNet::" + neuron_name(type), float_shape(2, -1, 1.5, 0.5),
                [type](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                    neural_net(m, FloatExprs{v.floats[0]}, IntArgs{0}, FloatExprs{v.floats[1]}, IntArgs{1},
                               FloatValArgs{0, -0.5}, FloatValArgs{2}, IntArgs{0}, IntArgs{0, 0}, type);
                },
                contained([type](const Values& x, const Assignment&) { return neuron_holds(x, type); }));
    }

    void
    create_flatzinc() {
        (void)new NativeTest(
            "Float::FlatZinc::Plus", grid(3),
            [](Gecode::Model& m, const ModelVariables& v, const Posting&) {
                flatzinc_float_plus(m, v.floats[0], v.floats[1], v.floats[2]);
            },
            [](Space& home, const NativeVariables& v, const Posting&) {
                linear(home, FloatValArgs{1, 1, -1}, v.floats, FRT_EQ, 0);
            },
            default_level());
    }

    /// Register the float semantic tests
    class Create {
    public:
        Create() {
            create_relations();
            create_expressions();
            create_arithmetic();
            create_elements();
            create_sorting();
            create_extrema();
            create_conditionals();
            create_piecewise();
            create_flatzinc();
        }
    };

    Create create;

}} // namespace Test::Model::Semantic

#endif

// STATISTICS: test-model
