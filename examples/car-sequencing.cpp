/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2009
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment:
 *     http://www.gecode.dev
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
 *
 */

#include <gecode/model/driver.hh>

#include <iomanip>

using namespace Gecode;

// Problems
namespace {
    // Problem data
    extern const int* problems[];
    // Number of problems
    extern const unsigned int n_problems;
} // namespace

namespace {
    /**
     * \brief %Options for car sequencing problems
     *
     * \relates CarSequence
     */
    class CarOptions : public ModelDriverOptions<SizeOptions> {
    private:
        /// Max slack parameter
        Driver::UnsignedIntOption _max_stalls;

    public:
        /// Initialize options for example with name \a s
        CarOptions(const char* s)
            : ModelDriverOptions<SizeOptions>(s), _max_stalls("maxstall", "Maximum numbere of stalls", 30) {
            // Add options
            add(_max_stalls);
        }
        /// Parse options from arguments \a argv (number is \a argc)
        void
        parse(int& argc, char* argv[]) {
            ModelDriverOptions<SizeOptions>::parse(argc, argv);
        }
        /// Get max stalls
        int
        max_stalls() const {
            return _max_stalls.value();
        }
    };

    /**
     * \brief Propagator that pushes all occurrences of a value to the end.
     *
     * This propagator uses a variable array \f$x=\langle
     * x_1,x_2,\ldots,x_n\rangle\f$, a variable \f$y\f$, and a value
     * \f$val\f$. It It makes sure that the last \f$y\f$ variables of
     * \f$x\f$ are assigned the value, and that the value does not
     * appear in the rest of the array. Furthermore, the constraint
     * ensure that \$fval\$f isnot adjacent to \$fval-1\$f.
     *
     * Since the propagator is custom-made for the car sequencing
     * example, it relies on the fact that the value will be equal to
     * the upper bound to speed up computation. For example, it can
     * safely rely on only subscribing to bound events.
     *
     * \relates CarSequence
     */
    template <class View>
    class PushToEnd : public NaryOnePropagator<View, Int::PC_INT_BND> {
    protected:
        using NaryOnePropagator<View, Int::PC_INT_BND>::x;
        using NaryOnePropagator<View, Int::PC_INT_BND>::y;
        int val;

        /// Constructor for cloning \a p
        PushToEnd(Space& home, PushToEnd& p);
        /// Constructor for posting
        PushToEnd(Space& home, ViewArray<View>& x0, View y0, int val0);

    public:
        /// Constructor for rewriting \a p during cloning
        PushToEnd(Space& home, Propagator& p, ViewArray<View>& x0, View y0, int val0);
        /// Copy propagator during cloning
        Actor* copy(Space& home) override;
        /// Perform propagation
        ExecStatus propagate(Space& home, const ModEventDelta& med) override;
        /// Post propagator
        static ExecStatus post(Space& home, ViewArray<View>& x0, View y0, int val0);
    };

    template <class View>
    inline PushToEnd<View>::PushToEnd(Space& home, ViewArray<View>& x0, View y0, int val0)
        : NaryOnePropagator<View, Int::PC_INT_BND>(home, x0, y0), val(val0) {}

    template <class View>
    ExecStatus
    PushToEnd<View>::post(Space& home, ViewArray<View>& x0, View y0, int val0) {
        (void)new (home) PushToEnd<View>(home, x0, y0, val0);
        return ES_OK;
    }

    template <class View>
    inline PushToEnd<View>::PushToEnd(Space& home, PushToEnd<View>& p)
        : NaryOnePropagator<View, Int::PC_INT_BND>(home, p), val(p.val) {}

    template <class View>
    inline PushToEnd<View>::PushToEnd(Space& home, Propagator& p, ViewArray<View>& x0, View y0, int val0)
        : NaryOnePropagator<View, Int::PC_INT_BND>(home, p, x0, y0), val(val0) {}

    template <class View>
    Actor*
    PushToEnd<View>::copy(Space& home) {
        return new (home) PushToEnd<View>(home, *this);
    }

    template <class View>
    ExecStatus
    PushToEnd<View>::propagate(Space& home, const ModEventDelta&) {
        // Find number of required positions
        int min = 0;
        for (int i = x.size(); i-- && x[i].min() >= val - 1;) {
            ++min;
        }
        // Find number of possible positions
        int max = 0;
        {
            int i = x.size();
            while (i--) {
                if (x[i].max() != val)
                    break;
                ++max;
                if (max >= y.max())
                    break;
            }
            // No variables later than max can have value val
            while (i--) {
                GECODE_ME_CHECK(x[i].le(home, val));
            }
        }

        // Constrain y to be in {min..max}
        GECODE_ME_CHECK(y.gq(home, min));
        GECODE_ME_CHECK(y.lq(home, max));

        // At least the y.min() last values have value val
        for (int i = 0, pos = x.size() - 1; i < y.min(); ++i, --pos) {
            GECODE_ME_CHECK(x[pos].eq(home, val));
        }

        return y.assigned() ? home.ES_SUBSUMED(*this) : ES_FIX;
    }

    /** \brief Post PushToEnd propagator.
     */
    void
    push_to_end(Space& home, const IntVarArgs& x, IntVar y, int val) {
        ViewArray<Int::IntView> vx(home, x);
        Int::IntView vy(y);
        GECODE_ES_FAIL(PushToEnd<Int::IntView>::post(home, vx, vy, val));
    }

} // namespace

/**
 * \file
 * \brief %Example: Car sequencing
 *
 * See problem 1 at http://www.csplib.org/.
 *
 * This model uses extra stall-slots instead of violations, as proposed
 * in "Combining Forces to Solve the Car Sequencing Problem", Perron
 * and Shaw, CPAIOR 2004.
 *
 * \ingroup Example
 */
enum { BRANCH_INORDER, BRANCH_MIDDLE };

enum { PROP_REGULAR, PROP_CUSTOM };

static Model
car_sequencing_model(const CarOptions& opt) {

    const int problem = static_cast<int>(opt.size());
    const int car_count = problems[problem][0];
    const int option_count = problems[problem][1];
    const int class_count = problems[problem][2];
    const int max_stalls = opt.max_stalls();
    const int stall_value = class_count;
    const int end_value = class_count + 1;
    Model model;
    IntRef stall_count = model.int_var(0, max_stalls);
    IntRef end_count = model.int_var(0, max_stalls);
    const int nslots = car_count + max_stalls;
    auto s = model.int_vars(nslots, 0, class_count + 1);

    const int* problem_cursor = problems[problem] + 3;
    IntArgs maximum(option_count), block(option_count);
    for (int i = 0; i < option_count; ++i)
        maximum[i] = *problem_cursor++;
    for (int i = 0; i < option_count; ++i)
        block[i] = *problem_cursor++;
    IntArgs ncc(class_count);
    IntSetArgs classes(option_count);
    std::vector<std::vector<int>> class_data(static_cast<std::size_t>(option_count));
    for (int c = 0; c < class_count; ++c) {
        problem_cursor++;
        ncc[c] = *problem_cursor++;
        for (int o = 0; o < option_count; ++o)
            if (*problem_cursor++)
                class_data[o].push_back(c);
    }
    for (int o = 0; o < option_count; ++o) {
        const auto& values = class_data[o];
        classes[o] = IntSet(values.data(), static_cast<int>(values.size()));
    }

    IntSetArgs cardinalities(class_count + 2);
    for (int i = 0; i < class_count; ++i)
        cardinalities[i] = IntSet(ncc[i], ncc[i]);
    cardinalities[stall_value] = IntSet(0, max_stalls);
    cardinalities[end_value] = IntSet(0, max_stalls);
    count(model, s, cardinalities);
    count(model, s, stall_value, IRT_EQ, stall_count);
    count(model, s, end_value, IRT_EQ, end_count);
    rel(model, stall_count + end_count == max_stalls);

    IntSet one(1, 1);
    for (int o = option_count; o--;) {
        std::vector<Model::BoolExpr> option;
        option.reserve(s.size());
        for (IntRef car : s) {
            BoolAux present = model.bool_aux();
            dom(model, car, classes[o], eqv(present));
            option.emplace_back(present);
        }
        sequence(model, option, one, block[o], 0, maximum[o]);
    }

    if (opt.propagation() == PROP_REGULAR) {
        IntArgs class_values(class_count), class_or_stall_values(class_count + 1);
        for (int i = class_count; i--;) {
            class_values[i] = i;
            class_or_stall_values[i] = i;
        }
        class_or_stall_values[class_count] = stall_value;
        REG regular = *REG(class_values) + REG(class_or_stall_values) + *REG(end_value);
        extensional(model, s, regular);
        for (int pos = nslots - 1, i = 0; i < max_stalls; ++i, --pos) {
            BoolAux required = model.bool_aux();
            rel(model, end_count > i, eqv(required));
            rel(model, s[pos] == end_value, imp(required));
        }
    } else {
        post(model, "car-sequencing push to end", {Model::IntExprArgs(s) << end_count},
             ModelPropagatorCallback([s, end_count, end_value](ModelPropagatorContext& context) {
                 push_to_end(context.home(), context.var(s), context.var(end_count), end_value);
             }));
    }

    if (opt.branching() == BRANCH_INORDER) {
        branch(model, s, INT_VAR_NONE(), INT_VAL_MIN());
    } else {
        std::vector<IntRef> middle;
        middle.reserve(s.size());
        const int mid = nslots / 2;
        middle.push_back(s[mid]);
        for (int i = 1; middle.size() < s.size(); ++i) {
            if (mid - i >= 0)
                middle.push_back(s[mid - i]);
            if (mid + i < nslots)
                middle.push_back(s[mid + i]);
        }
        branch(model, middle, INT_VAR_NONE(), INT_VAL_MIN());
    }

    minimize(model, stall_count);
    output_callback(
        model, "car-sequencing", {Model::IntExprArgs(s) << stall_count << end_count},
        [s, stall_count, end_count, nslots, class_count, stall_value, end_value](ModelOutputContext& context) {
            const int width = class_count > 9 ? 2 : 1;
            const char* space = class_count > 9 ? " " : "";
            context.stream() << "Stall slots=" << context.var(stall_count) << ", End slots=" << context.var(end_count)
                             << '\n';
            int i = 0;
            for (; i < nslots; ++i) {
                const IntVar slot = context.var(s[i]);
                if (!slot.assigned())
                    context.stream() << space << "? ";
                else if (slot.val() == end_value)
                    break;
                else if (slot.val() == stall_value)
                    context.stream() << space << "_ ";
                else
                    context.stream() << std::setw(width) << slot.val() << " ";
                if ((i + 1) % 20 == 0)
                    context.stream() << '\n';
            }
            if (i % 20)
                context.stream() << '\n';
            context.stream() << '\n';
        });
    return model;
}

int
main(int argc, char* argv[]) {
    CarOptions opt("CarSequencing");
    opt.solutions(0);
    opt.size(0);
    opt.branching(BRANCH_INORDER);
    opt.branching(BRANCH_INORDER, "inorder");
    opt.branching(BRANCH_MIDDLE, "middle");
    opt.propagation(PROP_CUSTOM);
    opt.propagation(PROP_REGULAR, "regular");
    opt.propagation(PROP_CUSTOM, "custom");
    opt.parse(argc, argv);
    if (opt.size() >= n_problems) {
        std::cerr << "Error: size must be between 0 and " << n_problems - 1 << '\n';
        return 1;
    }

    Model model = car_sequencing_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

namespace {
    /// Problems from CSPLib

    /// Simple initial example
    const int p0[] = {10, 5, 6, 1, 2, 1, 2, 1, 2, 3, 3, 5, 5, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 0, 0, 1, 0, 2,
                      2,  0, 1, 0, 0, 1, 3, 2, 0, 1, 0, 1, 0, 4, 2, 1, 0, 1, 0, 0, 5, 2, 1, 1, 0, 0, 0};

    // ---------------------------------
    //  Problem 4/72  (Regin & Puget   // 1)
    // ---------------------------------
    const int p1[] = {
        100, 5, 22, 1, 2, 1, 2,  1, 2, 3, 3, 5, 5, 0,  6, 1, 0, 0, 1, 0, 1,  10, 1, 1, 1, 0, 0, 2,
        2,   1, 1,  0, 0, 1, 3,  2, 0, 1, 1, 0, 0, 4,  8, 0, 0, 0, 1, 0, 5,  15, 0, 1, 0, 0, 0, 6,
        1,   0, 1,  1, 1, 0, 7,  5, 0, 0, 1, 1, 0, 8,  2, 1, 0, 1, 1, 0, 9,  3,  0, 0, 1, 0, 0, 10,
        2,   1, 0,  1, 0, 0, 11, 1, 1, 1, 1, 0, 1, 12, 8, 0, 1, 0, 1, 0, 13, 3,  1, 0, 0, 1, 1, 14,
        10,  1, 0,  0, 0, 0, 15, 4, 0, 1, 0, 0, 1, 16, 4, 0, 0, 0, 0, 1, 17, 2,  1, 0, 0, 0, 1, 18,
        4,   1, 1,  0, 0, 0, 19, 6, 1, 1, 0, 1, 0, 20, 1, 1, 0, 1, 0, 1, 21, 1,  1, 1, 1, 1, 1,
    };

    // --------------------------------
    //  Problem 6/76, (Regin & Puget   // 2)
    // --------------------------------
    const int p2[] = {
        100, 5, 22, 1, 2, 1, 2,  1, 2, 3, 3, 5, 5, 0,  13, 1, 0, 0, 0, 0, 1,  8,  0, 0, 0, 1, 0, 2,
        7,   0, 1,  0, 0, 0, 3,  1, 1, 0, 0, 1, 0, 4,  12, 0, 0, 1, 0, 0, 5,  5,  0, 1, 0, 1, 0, 6,
        5,   0, 0,  1, 1, 0, 7,  6, 0, 1, 1, 0, 0, 8,  3,  1, 0, 0, 0, 1, 9,  12, 1, 1, 0, 0, 0, 10,
        8,   1, 1,  0, 1, 0, 11, 2, 1, 0, 0, 1, 1, 12, 2,  1, 1, 1, 0, 0, 13, 1,  0, 1, 0, 1, 1, 14,
        4,   1, 0,  1, 0, 0, 15, 4, 0, 1, 0, 0, 1, 16, 1,  1, 1, 0, 1, 1, 17, 2,  1, 0, 1, 1, 0, 18,
        1,   0, 0,  0, 0, 1, 19, 1, 1, 1, 1, 1, 0, 20, 1,  1, 1, 0, 0, 1, 21, 1,  0, 1, 1, 1, 0,
    };

    // ---------------------------------
    //  Problem 10/93, (Regin & Puget   // 3)
    // ---------------------------------
    const int p3[] = {
        100, 5, 25, 1,  2,  1,  2, 1, 2, 3,  3,  5,  5,  0, 7, 1,  0,  0,  1,  0,  1, 11, 1, 1,  0,  0,  0,
        2,   1, 0,  1,  1,  1,  1, 3, 3, 1,  0,  1,  0,  0, 4, 15, 0,  1,  0,  0,  0, 5,  2, 1,  0,  1,  1,
        0,   6, 8,  0,  1,  0,  1, 0, 7, 5,  0,  0,  1,  0, 0, 8,  3,  0,  0,  0,  1, 0,  9, 4,  0,  1,  1,
        1,   0, 10, 5,  1,  0,  0, 0, 0, 11, 2,  1,  1,  1, 0, 1,  12, 6,  0,  1,  1, 0,  0, 13, 2,  0,  0,
        1,   0, 1,  14, 2,  0,  1, 0, 0, 1,  15, 4,  1,  1, 1, 1,  0,  16, 3,  1,  0, 0,  0, 1,  17, 5,  1,
        1,   0, 1,  0,  18, 2,  1, 1, 1, 0,  0,  19, 4,  1, 1, 0,  0,  1,  20, 1,  1, 0,  0, 1,  1,  21, 1,
        1,   1, 0,  1,  1,  22, 1, 0, 1, 0,  1,  1,  23, 1, 0, 1,  1,  0,  1,  24, 2, 0,  0, 0,  0,  1,
    };

    // --------------
    //  Problem 16/81,
    // --------------
    const int p4[] = {
        100, 5, 26, 1, 2, 1, 2,  1, 2, 3, 3, 5, 5, 0,  10, 1, 0, 0, 0, 0, 1,  2,  0, 0, 0, 0, 1, 2,
        8,   0, 1,  0, 1, 0, 3,  8, 0, 0, 0, 1, 0, 4,  6,  0, 1, 1, 0, 0, 5,  11, 0, 1, 0, 0, 0, 6,
        3,   0, 0,  1, 0, 0, 7,  2, 0, 0, 1, 1, 0, 8,  7,  1, 1, 0, 0, 0, 9,  2,  1, 0, 0, 1, 1, 10,
        4,   1, 0,  1, 0, 0, 11, 7, 1, 0, 0, 1, 0, 12, 1,  1, 1, 1, 0, 1, 13, 3,  0, 1, 1, 1, 0, 14,
        4,   0, 1,  0, 0, 1, 15, 5, 1, 1, 1, 0, 0, 16, 2,  1, 1, 0, 0, 1, 17, 1,  1, 0, 1, 1, 1, 18,
        2,   1, 0,  1, 1, 0, 19, 3, 1, 0, 0, 0, 1, 20, 2,  0, 1, 1, 0, 1, 21, 1,  0, 1, 0, 1, 1, 22,
        3,   1, 1,  0, 1, 0, 23, 1, 0, 0, 1, 1, 1, 24, 1,  1, 1, 1, 1, 1, 25, 1,  1, 1, 1, 1, 0,
    };

    // ----------------------------------
    //  Problem 19/71,  (Regin & Puget   // 4)
    // ----------------------------------
    const int p5[] = {
        100, 5,  23, 1,  2, 1, 2, 1, 2,  3,  3,  5, 5,  0, 2, 0,  0,  0,  1, 1, 1, 2, 0,  0,  1,  0,  1,  2, 5,
        0,   1,  1,  1,  0, 3, 4, 0, 0,  0,  1,  0, 4,  4, 0, 1,  0,  1,  0, 5, 1, 1, 1,  0,  0,  1,  6,  3, 1,
        1,   1,  0,  1,  7, 4, 0, 0, 1,  0,  0,  8, 19, 0, 1, 0,  0,  0,  9, 7, 1, 1, 0,  1,  0,  10, 10, 1, 0,
        0,   0,  0,  11, 1, 0, 0, 1, 1,  0,  12, 5, 1,  1, 1, 1,  0,  13, 2, 1, 0, 1, 1,  0,  14, 6,  1,  1, 0,
        0,   0,  15, 4,  1, 1, 1, 0, 0,  16, 8,  1, 0,  0, 1, 0,  17, 1,  1, 0, 0, 0, 1,  18, 4,  0,  1,  1, 0,
        0,   19, 2,  0,  0, 0, 0, 1, 20, 4,  0,  1, 0,  0, 1, 21, 1,  1,  1, 0, 1, 1, 22, 1,  0,  1,  1,  0, 1,
    };

    const int* problems[] = {
        &p0[0], &p1[0], &p2[0], &p3[0], &p4[0], &p5[0],
    };

    /// The number of instances
    const unsigned int n_problems = sizeof(problems) / sizeof(int*);
}; // namespace

// STATISTICS: example-any
