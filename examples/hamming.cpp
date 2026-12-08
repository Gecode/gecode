/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2004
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

class HammingOptions : public ModelOptions {
private:
    Driver::UnsignedIntOption _bits;
    Driver::UnsignedIntOption _distance;
    Driver::UnsignedIntOption _size;

public:
    HammingOptions(const char* s, unsigned int bits0, unsigned int distance0, unsigned int size0)
        : ModelOptions(s), _bits("bits", "word size in bits", bits0),
          _distance("distance", "minimum distance", distance0), _size("size", "number of symbols", size0) {
        add(_bits);
        add(_distance);
        add(_size);
    }
    unsigned int
    bits() const {
        return _bits.value();
    }
    unsigned int
    distance() const {
        return _distance.value();
    }
    unsigned int
    size() const {
        return _size.value();
    }
};

/**
 * \file
 * \brief %Example: Generating %Hamming codes
 *
 * Generate a Hamming code that fits in b-bit words to code n symbols where
 * the Hamming distance between every two symbol codes is at least d.
 * The Hamming distance between two words is the number of bit positions
 * where they differ.
 *
 * \ingroup Example
 */
static Model
hamming(const HammingOptions& opt) {
    Model model;
    IntSet universe(1, static_cast<int>(opt.bits()));
    auto x = model.set_vars(opt.size(), IntSet::empty, universe);

    if (opt.trace() != 0)
        trace(model, x, opt.trace());

    const auto levels = ModelExprPropLevels(opt.ipl());
    std::vector<SetAux> complement;
    complement.reserve(x.size());
    for (SetRef value : x)
        complement.push_back(expr(model, -value, levels));

    for (std::size_t i = 0; i < x.size(); i++)
        for (std::size_t j = i + 1; j < x.size(); j++)
            rel(model,
                cardinality(x[j] & complement[i]) + cardinality(x[i] & complement[j]) >=
                    static_cast<int>(opt.distance()),
                levels);

    branch(model, x, SET_VAR_NONE(), SET_VAL_MIN_INC());
    for (std::size_t i = 0; i < x.size(); i++) {
        output_text(model, "\t[" + std::to_string(i) + "] = ");
        output(model, x[i]);
        output_text(model, "\n");
    }
    return model;
}

int
main(int argc, char* argv[]) {
    HammingOptions opt("Hamming", 20, 3, 32);
    opt.parse_strict(argc, argv);

    Model model = hamming(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
