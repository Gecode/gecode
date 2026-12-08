/*
 *  Main authors:
 *     Raphael Reischuk <reischuk@cs.uni-sb.de>
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Raphael Reischuk, 2008
 *     Guido Tack, 2008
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

#include <gecode/model/driver.hh>

#include <vector>

using namespace Gecode;

namespace {

    /**
     * \brief Reader spec for DIMACS CNF files
     *
     * See Instance::Spec for the spec language.
     *
     * \relates Sat
     */
    const char* instance_spec = R"(format dimacs-cnf

comment "c"
stop "%"                    # SATLIB files end with "%" and "0"
line "p cnf {vars:0..gecode.int_max} {clauses:0..}"
repeat clauses {
  list clause: -vars..vars until 0   # the terminating 0 is not stored
}
)";

} // namespace

/**
 * \file
 * \brief %Example: CNF SAT solver
 *
 * SAT finds assignments of Boolean variables such
 * that a set of clauses is satisfied or shows that
 * no such assignment exists.
 *
 * The clauses are read from a DIMACS CNF file with a
 * reader spec, and a clause propagator is posted for each
 * of them.
 *
 * Format of dimacs CNF files:
 *
 * A dimacs file starts with comments (each line
 * starts with c). The number of variables and the
 * number of clauses is defined by the line
 *
 *    p cnf \<variables\> \<clauses\>
 *
 * Then follow the clauses. A positive literal is denoted
 * by a positive integer, a negative literal is denoted by
 * the corresponding negative integer. Each clause is
 * terminated by 0, and clauses may span several lines.
 *
 * c sample CNF file
 * p cnf 3 2
 * 3 -1 0
 * 1 2 -1 0
 *
 * Benchmarks on satlib.org, for instance,
 * are in the dimacs CNF format.
 *
 * \ingroup Example
 */
static Model
sat_model(const Instance::Data& d) {
    Model model;
    auto x = model.bool_vars(static_cast<int>(d.integer("vars")), 0, 1);
    for (int c = 0; c < d.size("clause"); c++) {
        std::vector<BoolRef> positives, negatives;
        for (int l : d.ints("clause", {c}))
            if (l > 0)
                positives.push_back(x[l - 1]);
            else
                negatives.push_back(x[-l - 1]);
        clause(model, BOT_OR, positives, negatives, 1);
    }

    branch(model, x, BOOL_VAR_AFC_MAX(), BOOL_VAL_MIN());
    ModelOutputFormat format;
    format.separator = ", ";
    format.boolalpha = false;
    output_text(model, "solution:\n{");
    output(model, x, format);
    output_text(model, "}\n");
    return model;
}

int
main(int argc, char* argv[]) {
    ModelDriverOptions<InstanceOptions> opt("SAT", instance_spec);
    opt.parse(argc, argv);
    if (argc > 2) {
        std::cerr << "Error: unexpected arguments after the DIMACS file" << '\n';
        return 1;
    }

    if (!opt.is_file()) {
        if (opt.instance() == nullptr)
            std::cerr << "Error: no DIMACS file given" << '\n';
        else
            std::cerr << "Error: cannot read file '" << opt.instance() << "'" << '\n';
        return 1;
    }
    Instance::Data d;
    try {
        d = opt.data();
    } catch (const Instance::Error& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }

    run_model(opt, sat_model(d));
    return 0;
}

// STATISTICS: example-any
