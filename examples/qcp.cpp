/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Contributing authors:
 *     Samuel Gagnon <samuel.gagnon92@gmail.com>
 *
 *  Copyright:
 *     Christian Schulte, 2015
 *     Samuel Gagnon, 2018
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
 */

#include <gecode/model/driver.hh>

#include <vector>

using namespace Gecode;

namespace {
    const int n_seeds = 32;
    const unsigned int seeds[n_seeds] = {
        4156683608, 97006981,   1375463525, 841714419,  715462902,  2418870981, 1624092856, 123015042,
        2456879733, 1964065250, 2622145091, 3852245775, 205913142,  1921802200, 3118573517, 315803625,
        1823610061, 3329660933, 3706705607, 2648334003, 424666975,  1774959171, 4178564660, 52701009,
        2475642041, 2171371390, 1476278023, 2270518404, 2981774515, 910724046,  92053990,   1980563460};

    class QCPOptions : public ModelDriverOptions<InstanceOptions> {
    protected:
        Driver::DoubleOption _tbf;

    public:
        explicit QCPOptions(const char* name)
            : ModelDriverOptions<InstanceOptions>(name), _tbf("tbf", "tie-breaking factor", 0.0) {
            add(_tbf);
        }
        double
        tbf() const {
            return _tbf.value();
        }
        void
        tbf(double value) {
            _tbf.value(value);
        }
        void
        parse(int& argc, char* argv[]) {
            ModelDriverOptions<InstanceOptions>::parse(argc, argv);
        }
    };

    extern const int* qcp[];
    extern const char* name[];

    class Spec {
        const int* data;
        int
        info(int i, int j) const {
            const int n = data[0];
            assert((i >= 0) && (i < n));
            assert((j >= 0) && (j < n));
            return data[1 + i * n + j];
        }
        static const int*
        find(const char* instance) {
            for (int i = 0; name[i] != nullptr; i++)
                if (!strcmp(instance, name[i]))
                    return qcp[i];
            return nullptr;
        }

    public:
        explicit Spec(const char* instance) : data(find(instance)) {}
        bool
        valid() const {
            return data != nullptr;
        }
        int
        size() const {
            return data[0];
        }
        bool
        assigned(int i, int j) const {
            return info(i, j) > 0;
        }
        int
        val(int i, int j) const {
            assert(assigned(i, j));
            return info(i, j) - 1;
        }
    };

    enum { PROP_BINARY, PROP_DISTINCT };
    enum { BRANCH_SIZE, BRANCH_AFC_SIZE, BRANCH_CBS_MAX_SD };

    /**
     * \file
     * \brief %Example: Quasigroup completion
     *
     * \ingroup Example
     */
    Model
    qcp_model(const QCPOptions& opt, Model::IntRefArray& cells) {
        const Spec spec(opt.instance());
        const int n = spec.size();
        Model model;
        auto e = model.int_vars(n * n, 0, n - 1);
        cells = e;
        auto m = model.matrix(e, n, n);

        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                if (spec.assigned(i, j))
                    rel(model, m(i, j) == spec.val(i, j));

        switch (opt.propagation()) {
        case PROP_BINARY:
            for (int i = 0; i < n; i++)
                for (int k = 0; k < n; k++)
                    for (int l = k + 1; l < n; l++) {
                        rel(model, m(i, k) != m(i, l));
                        rel(model, m(k, i) != m(l, i));
                    }
            break;
        case PROP_DISTINCT:
            for (int i = 0; i < n; i++) {
                distinct(model, m.row(i), opt.ipl());
                distinct(model, m.column(i), opt.ipl());
            }
            break;
        }

        if (opt.assets() == 0) {
            switch (opt.branching()) {
            case BRANCH_CBS_MAX_SD:
#ifdef GECODE_HAS_CBS
            {
                branch(model, "qcp CBS branch", {e}, ModelBrancherCallback([e](ModelBrancherContext& context) {
                           cbs_branch(context.home(), context.var(e));
                       }));
            }
#endif
                [[fallthrough]];
            case BRANCH_SIZE:
                branch(model, e, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
                break;
            case BRANCH_AFC_SIZE:
                branch(model, e, INT_VAR_AFC_SIZE_MAX(opt.decay()), INT_VAL_MIN());
                break;
            }
        }

        ModelOutputFormat format;
        format.row_separator = " ";
        format.width = 2;
        for (int i = 0; i < n; i++) {
            output_text(model, "\t");
            output(model, m.column(i), format);
            output_text(model, " \n");
        }
        return model;
    }

    /// Posts asset-specific branching on the cells for portfolio search.
    class QCPScript : public ModelScript {
        const QCPOptions& opt;
        const Model::IntRefArray& cells;

    public:
        QCPScript(const QCPOptions& options, const CompiledModel& model, const Model::IntRefArray& cells0)
            : ModelScript(options, model), opt(options), cells(cells0) {}
        /// Constructor for cloning \a other
        // NOLINTNEXTLINE(modernize-use-equals-default)
        QCPScript(QCPScript& other) : ModelScript(other), opt(other.opt), cells(other.cells) {}
        Gecode::Space*
        copy() override {
            return new QCPScript(*this);
        }
        void
        spoke(SpokeContext& sc) override {
            ModelScript::spoke(sc);
            if (sc.engine() != MetaEngine::Portfolio)
                return;
            const double tbf = opt.tbf();
            Rnd random(seeds[sc.asset() % n_seeds]);
            switch (opt.branching()) {
            case BRANCH_SIZE: {
                branch(*this, var(cells),
                       tiebreak(INT_VAR_SIZE_MIN([tbf](const Gecode::Space&, double worst, double best) {
                                    assert(worst >= best);
                                    return best + (worst - best) * tbf;
                                }),
                                INT_VAR_RND(random)),
                       INT_VAL_MIN());
            } break;
            case BRANCH_AFC_SIZE: {
                branch(*this, var(cells),
                       tiebreak(INT_VAR_AFC_SIZE_MAX(opt.decay(),
                                                     [tbf](const Gecode::Space&, double worst, double best) {
                                                         assert(best >= worst);
                                                         return best - (best - worst) * tbf;
                                                     }),
                                INT_VAR_RND(random)),
                       INT_VAL_MIN());
            } break;
            default:
                break;
            }
        }
    };
} // namespace

int
main(int argc, char* argv[]) {
    QCPOptions opt("QCP");

    opt.branching(BRANCH_AFC_SIZE);
    opt.branching(BRANCH_SIZE, "size");
    opt.branching(BRANCH_AFC_SIZE, "afc");
#ifdef GECODE_HAS_CBS
    opt.branching(BRANCH_CBS_MAX_SD, "maxSD");
#endif

    opt.ipl(IPL_DOM);
    opt.propagation(PROP_DISTINCT);
    opt.propagation(PROP_BINARY, "binary", "only binary disequality constraints");
    opt.propagation(PROP_DISTINCT, "distinct", "distinct constraints");
    opt.instance(name[0]);

    opt.parse(argc, argv);
    if (!Spec(opt.instance()).valid()) {
        std::cerr << "Error: unknown instance" << '\n';
        return 1;
    }
    Model::IntRefArray cells;
    Model model = qcp_model(opt, cells);
    ModelScript::run<QCPScript, DFS>(opt, std::move(model), cells);
    return 0;
}

#include "qcp-instances.hpp"

// STATISTICS: example-any
