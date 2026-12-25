/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2001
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

using namespace Gecode;

// Instances
extern const int* pi[];
extern const unsigned int n_pi;

/// Specifications for photo example
class PhotoSpec {
protected:
    /// Array of data
    const int* data;

public:
    /// Initialize
    PhotoSpec(int i) : data(pi[i]) {}
    /// Return number of people
    int
    people() const {
        return data[0];
    }
    /// Return number of preferences
    int
    preferences() const {
        return data[1];
    }
    /// Access preference \a p with position \a i
    int
    preference(int p, int i) const {
        return data[2 + 2 * p + i];
    }
};

/**
 * \file
 * \brief %Example: Placing people on a photo
 *
 * A group of people wants to take a group photo. Each person can give
 * preferences next to whom he or she wants to be placed on the
 * photo. The problem to be solved is to find a placement that
 * violates as few preferences as possible.
 *
 * \ingroup Example
 *
 */
namespace {
    /// Branching to use for model
    enum {
        BRANCH_NONE,    ///< Choose variables from left to right
        BRANCH_DEGREE,  ///< Choose variable with largest degree
        BRANCH_AFC_SIZE ///< Choose variable with largest afc over size
    };
    Model
    photo_model(const ModelSizeOptions& opt) {
        const PhotoSpec spec(opt.size());
        Model model;
        auto pos = model.int_vars(spec.people(), 0, spec.people() - 1);
        IntRef violations = model.int_var(0, spec.preferences());

        // Map preferences to violation
        Model::BoolExprArgs viol(spec.preferences());
        for (int i = 0; i < spec.preferences(); i++) {
            int pa = spec.preference(i, 0);
            int pb = spec.preference(i, 1);
            viol[i] = expr(model, abs(pos[pa] - pos[pb]) > 1);
        }
        rel(model, violations == sum(viol));

        distinct(model, pos, opt.ipl());

        // Break some symmetries
        rel(model, pos[0] < pos[1]);

        switch (opt.branching()) {
        case BRANCH_NONE:
            branch(model, pos, INT_VAR_NONE(), INT_VAL_MIN());
            break;
        case BRANCH_DEGREE:
            branch(model, pos, tiebreak(INT_VAR_DEGREE_MAX(), INT_VAR_SIZE_MIN()), INT_VAL_MIN());
            break;
        case BRANCH_AFC_SIZE:
            branch(model, pos, INT_VAR_AFC_SIZE_MAX(opt.decay()), INT_VAL_MIN());
            break;
        }

        minimize(model, violations);
        restart_relax(model, pos);
        ModelOutputFormat format;
        format.separator = ", ";
        output_text(model, "\tpos[] = {");
        output(model, pos, format);
        output_text(model, "}\n\tviolations: ");
        output(model, violations);
        output_text(model, "\n");
        return model;
    }

} // namespace

/** \brief Main-function
 *  \relates Photo
 */
int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("Photo");
    opt.solutions(0);
    opt.size(1);
    opt.iterations(10);
    opt.ipl(IPL_BND);
    opt.relax(0.7);
    opt.time(10 * 1000);
    opt.branching(BRANCH_DEGREE);
    opt.branching(BRANCH_NONE, "none");
    opt.branching(BRANCH_DEGREE, "degree");
    opt.branching(BRANCH_AFC_SIZE, "afc");
    opt.parse(argc, argv);
    if (opt.size() >= n_pi) {
        std::cerr << "Error: size must be between 0 and " << n_pi - 1 << '\n';
        return 1;
    }
    Model model = photo_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

#include "photo-instances.hpp"

// STATISTICS: example-any
