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
#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/records/arithmetic.hh>
#include <gecode/model/passes.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <memory>
#include <utility>
#include <vector>

namespace Test::Model {

    using namespace Gecode;
    using ModelSupport::Compiled;
    using ModelSupport::Inspector;

    namespace {

        /// The posting forms that the parity cases exercise.
        enum class FactorForm { Gcd, Divides, Product, ProductMod, VariableProductMod };

        /// How a parity case reifies its posting.
        enum class Control { None, EqvVariable, ImpVariable, RimpVariable, EqvTrue, EqvFalse, ImpFalse, RimpTrue };

        constexpr Control controls[] = {Control::None,         Control::EqvVariable, Control::ImpVariable,
                                        Control::RimpVariable, Control::EqvTrue,     Control::EqvFalse,
                                        Control::ImpFalse,     Control::RimpTrue};

        /**
         * A parity case over integer variables with the domains in bounds.
         * factors and result are variable positions; result is unused by
         * Divides. modulus is the constant of ProductMod and the variable
         * position of VariableProductMod.
         */
        struct FactorCase {
            const char* name;
            FactorForm form;
            std::vector<std::pair<int, int>> bounds;
            std::vector<int> factors;
            int result;
            int modulus;
        };

        const std::vector<FactorCase>&
        factor_cases() {
            static const std::vector<FactorCase> cases = {
                {"gcd", FactorForm::Gcd, {{-3, 3}, {-3, 3}, {-3, 3}}, {0, 1}, 2, 0},
                {"gcd-shared", FactorForm::Gcd, {{-3, 3}, {-3, 3}}, {0, 0}, 1, 0},
                {"divides", FactorForm::Divides, {{-2, 3}, {-2, 3}}, {0, 1}, 0, 0},
                {"product-empty", FactorForm::Product, {{-2, 3}}, {}, 0, 0},
                {"product-single", FactorForm::Product, {{-2, 2}, {-3, 3}}, {0}, 1, 0},
                {"product-shared", FactorForm::Product, {{-2, 2}, {-1, 2}, {-4, 4}}, {0, 0, 1}, 2, 0},
                {"product-mod-constant", FactorForm::ProductMod, {{-2, 2}, {-1, 2}, {-1, 3}}, {0, 1}, 2, 3},
                {"product-mod-variable",
                 FactorForm::VariableProductMod,
                 {{-1, 2}, {0, 2}, {0, 3}, {0, 3}},
                 {0, 1},
                 3,
                 2},
                {"product-mod-empty", FactorForm::VariableProductMod, {{0, 3}, {-1, 2}}, {}, 1, 0},
            };
            return cases;
        }

        ReifyMode
        control_mode(Control control) {
            switch (control) {
            case Control::ImpVariable:
            case Control::ImpFalse:
                return RM_IMP;
            case Control::RimpVariable:
            case Control::RimpTrue:
                return RM_RIMP;
            default:
                return RM_EQV;
            }
        }

        Gecode::Model::Reify
        model_reification(Control control, BoolRef variable) {
            switch (control) {
            case Control::EqvVariable:
                return eqv(variable);
            case Control::ImpVariable:
                return imp(variable);
            case Control::RimpVariable:
                return rimp(variable);
            case Control::EqvTrue:
                return eqv(true);
            case Control::EqvFalse:
                return eqv(false);
            case Control::ImpFalse:
                return imp(false);
            default:
                return rimp(true);
            }
        }

        std::pair<unsigned int, unsigned int>
        actors(const Space& space) {
            unsigned int propagators = 0, branchers = 0;
            for (Propagators p(space, PropagatorGroup::all); p(); ++p)
                ++propagators;
            for (Branchers b(space, BrancherGroup::all); b(); ++b)
                ++branchers;
            return {propagators, branchers};
        }

        /// The native posting of a parity case with a literal control.
        class NativeFactor : public Space {
        public:
            IntVarArray x;
            NativeFactor(const FactorCase& c, Control control) {
                IntVarArgs variables;
                for (const auto& bound : c.bounds)
                    variables << IntVar(*this, bound.first, bound.second);
                x = IntVarArray(*this, variables);
                post(c, control);
                branch(*this, x, INT_VAR_NONE(), INT_VAL_MIN());
            }
            NativeFactor(NativeFactor& source) : Space(source) {
                x.update(*this, source.x);
            }
            Space*
            copy() override {
                return new NativeFactor(*this);
            }
            std::vector<int>
            values() const {
                std::vector<int> tuple;
                tuple.reserve(x.size());
                for (auto xi : x)
                    tuple.push_back(xi.val());
                return tuple;
            }

        private:
            Reify
            reification(Control control) {
                const int value = (control == Control::EqvTrue || control == Control::RimpTrue) ? 1 : 0;
                return Reify(BoolVar(*this, value, value), control_mode(control));
            }
            void
            post(const FactorCase& c, Control control) {
                IntVarArgs f;
                for (int i : c.factors)
                    f << x[i];
                const Reify r = reification(control);
                switch (c.form) {
                case FactorForm::Gcd:
                    gcd(*this, f[0], f[1], x[c.result], r);
                    break;
                case FactorForm::Divides:
                    divides(*this, f[0], f[1], r);
                    break;
                case FactorForm::Product:
                    product(*this, f, x[c.result], r);
                    break;
                case FactorForm::ProductMod:
                    product_mod(*this, f, c.modulus, x[c.result], r);
                    break;
                case FactorForm::VariableProductMod:
                    product_mod(*this, f, x[c.modulus], x[c.result], r);
                    break;
                }
            }
        };

        /// The Model posting of a parity case over \a x with a literal control.
        void
        post_model(Gecode::Model& model, const FactorCase& c, Control control, const std::vector<IntRef>& x) {
            Gecode::Model::IntExprArgs f;
            for (int i : c.factors)
                f << x[i];
            const Gecode::Model::Reify q = model_reification(control, BoolRef());
            switch (c.form) {
            case FactorForm::Gcd:
                gcd(model, f[0], f[1], x[c.result], q);
                break;
            case FactorForm::Divides:
                divides(model, f[0], f[1], q);
                break;
            case FactorForm::Product:
                product(model, f, x[c.result], q);
                break;
            case FactorForm::ProductMod:
                product_mod(model, f, c.modulus, x[c.result], q);
                break;
            case FactorForm::VariableProductMod:
                product_mod(model, f, x[c.modulus], x[c.result], q);
                break;
            }
        }

        std::vector<std::vector<int>>
        native_solutions(NativeFactor& native) {
            DFS<NativeFactor> search(&native);
            std::vector<std::vector<int>> tuples;
            while (std::unique_ptr<NativeFactor> solution{search.next()})
                tuples.push_back(solution->values());
            std::ranges::sort(tuples);
            return tuples;
        }

        std::vector<std::vector<int>>
        model_solutions(const CompiledModel& compiled, const std::vector<IntRef>& x) {
            auto root = compiled.root();
            DFS<ModelSpace> search(root.get());
            std::vector<std::vector<int>> tuples;
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                std::vector<int> tuple;
                tuple.reserve(x.size());
                for (IntRef variable : x)
                    tuple.push_back(solution->var(variable).val());
                tuples.push_back(tuple);
            }
            std::ranges::sort(tuples);
            return tuples;
        }

        /// Whether \a tuples has a solution with a zero modulus at \a position.
        bool
        has_zero_modulus(const std::vector<std::vector<int>>& tuples, int position) {
            return std::ranges::any_of(tuples, [position](const std::vector<int>& tuple) {
                return tuple[static_cast<std::size_t>(position)] == 0;
            });
        }

        /**
         * Whether \a post throws \a Exception and leaves the operation count
         * and edit revision of \a model unchanged.
         */
        template <class Exception, class Post>
        bool
        rejects(const Gecode::Model& model, const char* name, Post post) {
            const std::size_t operations = model.operation_count();
            const std::uint64_t revision = Inspector::revision(model);
            try {
                post();
            } catch (const Exception&) {
                if (model.operation_count() == operations && Inspector::revision(model) == revision)
                    return true;
                olog << name << ": rejection changed the model\n";
                return false;
            }
            olog << name << ": not rejected\n";
            return false;
        }
    } // namespace

    class IntegerFactorNativeParity : public Test::Base {
    public:
        IntegerFactorNativeParity() : Test::Base("Model::Posting::Arithmetic::Factor::NativeParity") {}
        bool
        run() override {
            for (const FactorCase& c : factor_cases())
                for (Control control : {Control::EqvTrue, Control::EqvFalse, Control::ImpFalse, Control::RimpTrue})
                    if (!matches_native(c, control)) {
                        olog << "case " << c.name << " control " << static_cast<int>(control) << " differs\n";
                        return false;
                    }
            return true;
        }

    private:
        /// Literal controls, which the semantic registrations do not post.
        static bool
        matches_native(const FactorCase& c, Control control) {
            NativeFactor native(c, control);
            const auto expected = native_solutions(native);
            Gecode::Model model;
            std::vector<IntRef> x;
            x.reserve(c.bounds.size());
            for (const auto& bound : c.bounds)
                x.push_back(model.int_var(bound.first, bound.second));
            post_model(model, c, control, x);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            if (c.form == FactorForm::VariableProductMod && control == Control::EqvFalse &&
                !has_zero_modulus(expected, c.modulus))
                return false;
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full}) {
                const auto compiled = model.compile(level);
                if (model_solutions(compiled, x) != expected)
                    return false;
                if (level == ModelCompileLevel::Direct && native.status() != SS_FAILED &&
                    actors(*compiled.root()) != actors(native))
                    return false;
            }
            return true;
        }
    } integer_factor_native_parity;

    class IntegerFactorRejection : public Test::Base {
    public:
        IntegerFactorRejection() : Test::Base("Model::Posting::Arithmetic::Factor::Rejection") {}
        bool
        run() override {
            Gecode::Model m;
            const auto x = m.int_vars(3, -2, 2);
            const BoolRef b = m.bool_var();
            gcd(m, x[0], x[1], x[2]);
            Gecode::Model other;
            const IntRef foreign = other.int_var(0, 1);
            const Gecode::Model::IntExprArgs pair{x[0], x[1]};
            for (int modulus : {0, -1}) {
                if (!rejects<Int::OutOfLimits>(m, "nonpositive modulus", [&] { product_mod(m, pair, modulus, x[2]); }))
                    return false;
                for (Control control : controls)
                    if (control != Control::None && !rejects<Int::OutOfLimits>(m, "reified nonpositive modulus", [&] {
                            product_mod(m, pair, modulus, x[2], model_reification(control, b));
                        }))
                        return false;
            }
            return rejects<ModelInvalidArgument>(m, "compound result", [&] { gcd(m, x[0], x[1], x[2] + 1); }) &&
                   rejects<ModelInvalidArgument>(
                       m, "compound factor", [&] { product(m, Gecode::Model::IntExprArgs{x[0] + 1, x[1]}, x[2]); }) &&
                   rejects<ModelInvalidArgument>(m, "constant operand", [&] { gcd(m, x[0], x[1], 3); }) &&
                   rejects<ModelInvalidArgument>(m, "constant variable modulus",
                                                 [&] { product_mod(m, pair, Gecode::Model::IntExpr(3), x[2]); }) &&
                   rejects<ModelInvalidArgument>(m, "constant divisor", [&] { divides(m, 2, x[1], eqv(true)); }) &&
                   rejects<ModelInvalidArgument>(m, "constant divmod operand",
                                                 [&] { divmod(m, x[0], 2, x[1], x[2]); }) &&
                   rejects<ModelInvalidArgument>(m, "invalid propagation level",
                                                 [&] { product(m, pair, x[2], static_cast<IntPropLevel>(1024)); }) &&
                   rejects<ModelInvalidHandle>(m, "default control", [&] { divides(m, x[0], x[1], eqv(BoolRef())); }) &&
                   rejects<ModelInvalidHandle>(m, "foreign operand", [&] { gcd(m, foreign, x[1], x[2], eqv(b)); }) &&
                   rejects<ModelInvalidHandle>(m, "foreign factor", [&] {
                       product_mod(m, Gecode::Model::IntExprArgs{x[0], foreign}, x[1], x[2]);
                   });
        }
    } integer_factor_rejection;

    class IntegerFactorInspection : public Test::Base {
    public:
        IntegerFactorInspection() : Test::Base("Model::Posting::Arithmetic::Factor::Inspection") {}
        bool
        run() override {
            const std::pair<const char*, bool (*)()> checks[] = {
                {"compiled records", compiled_records},
                {"pass records", pass_records},
                {"common records", common_records},
                {"rejected posting", rejected_posting_retains_nothing}};
            for (const auto& check : checks)
                if (!check.second()) {
                    olog << check.first << " failed\n";
                    return false;
                }
            return true;
        }

    private:
        /// Post one record of each shape over int variables 0-3 and control 1.
        static void
        post_shapes(Gecode::Model& m) {
            const auto x = m.int_vars(4, -3, 3);
            (void)m.bool_var();
            const BoolRef control = m.bool_var();
            gcd(m, x[0], x[1], x[2]);
            divides(m, x[1], x[0], eqv(control));
            product_mod(m, {x[0], x[1], x[0]}, 5, x[3], imp(false));
            product_mod(m, Gecode::Model::IntExprArgs{}, x[2], x[3], IPL_DOM);
            divmod(m, x[3], x[2], x[1], x[0]);
        }
        /// Whether \a r has exactly the given modulus and reification flags.
        static bool
        has_flags(const ModelIntFactorRecord& r, bool constant_modulus, bool reified, bool false_control,
                  bool true_control) {
            const ModelReification c = r.reification();
            return r.constant_modulus() == constant_modulus && c.reified() == reified &&
                   (c.literal == false) == false_control && (c.literal == true) == true_control;
        }
        static bool
        compiled_records() {
            Gecode::Model m;
            post_shapes(m);
            const CompiledModel compiled = m.compile(ModelCompileLevel::Direct);
            const auto r = Compiled::IntFactor::records(compiled);
            if (r.size() != 5)
                return false;
            const auto gcd_factors = Compiled::IntFactor::factors(compiled, 0);
            const auto divides_factors = Compiled::IntFactor::factors(compiled, 1);
            const auto mod_factors = Compiled::IntFactor::factors(compiled, 2);
            if (r[0].opcode() != ModelIntFactorOpcode::Gcd || r[0].result() != 2 ||
                !has_flags(r[0], false, false, false, false) || r[0].reification().mode != RM_EQV ||
                r[0].modulus() != 0 || r[0].reification().control || gcd_factors.size() != 2 || gcd_factors[0] != 0 ||
                gcd_factors[1] != 1)
                return false;
            if (r[1].opcode() != ModelIntFactorOpcode::Divides || r[1].result() != 0 ||
                !has_flags(r[1], false, true, false, false) || r[1].reification().mode != RM_EQV ||
                r[1].reification().control != 1U || divides_factors.size() != 2 || divides_factors[0] != 1 ||
                divides_factors[1] != 0)
                return false;
            if (r[2].opcode() != ModelIntFactorOpcode::ProductMod || !has_flags(r[2], true, true, true, false) ||
                r[2].reification().mode != RM_IMP || r[2].modulus() != 5 || r[2].result() != 3 ||
                r[2].reification().control || mod_factors.size() != 3 || mod_factors[2] != 0)
                return false;
            if (r[3].opcode() != ModelIntFactorOpcode::ProductMod || !has_flags(r[3], false, false, false, false) ||
                r[3].modulus() != 2 || r[3].result() != 3 || r[3].ipl() != IPL_DOM ||
                !Compiled::IntFactor::factors(compiled, 3).empty())
                return false;
            const auto divmod_factors = Compiled::IntFactor::factors(compiled, 4);
            return !(r[4].opcode() != ModelIntFactorOpcode::DivMod || !has_flags(r[4], false, false, false, false) ||
                     r[4].result() != 0 || r[4].modulus() != 0 || divmod_factors.size() != 4 ||
                     divmod_factors[0] != 3 || divmod_factors[1] != 2 || divmod_factors[2] != 1 ||
                     divmod_factors[3] != 0);
        }
        static bool
        pass_records() {
            Gecode::Model m;
            post_shapes(m);
            ModelCompileOptions options(ModelCompileLevel::Direct);
            std::size_t seen = 0, factor_total = 0;
            bool rejected = false;
            model_add_pass(options, "test/observe-integer-factor", ModelPassPlacement::before("normalization"),
                           [&](ModelPassContext& context) {
                               const auto records = ModelIntFactor::records(context);
                               seen = records.size();
                               for (const auto& entry : records)
                                   factor_total += ModelIntFactor::factors(context, entry.index).size();
                               try {
                                   (void)ModelIntFactor::factors(context, seen);
                               } catch (const std::exception&) {
                                   rejected = true;
                               }
                           });
            (void)m.compile(options);
            return seen == 5 && factor_total == 11 && rejected;
        }
        static bool
        common_records() {
            Gecode::Model m;
            const auto y = m.int_vars(3, -2, 2);
            const BoolRef c = m.bool_var();
            const Gecode::Model::IntExprArgs pair{y[0], y[1]};
            product(m, pair, y[2]);
            product(m, pair, y[2]);
            product(m, pair, y[2], eqv(c));
            product(m, pair, y[2], imp(c));
            product(m, pair, y[2], eqv(true));
            product(m, pair, y[2], eqv(false));
            // The constant modulus 2 equals the index of the variable y[2].
            product_mod(m, {y[0]}, 2, y[1]);
            product_mod(m, {y[0]}, y[2], y[1]);
            ModelCompileOptions options(ModelCompileLevel::Advanced);
            options.disable_passes = {"auto-table"};
            const CompiledModel compiled = m.compile(options);
            return Compiled::IntFactor::records(compiled).size() == 7 && compiled.report().common_operations == 1;
        }
        static bool
        rejected_posting_retains_nothing() {
            Gecode::Model m;
            const IntRef x = m.int_var(0, 2);
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            const auto revision = Inspector::revision(m);
            try {
                product_mod(m, {x}, 0, x);
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            return Inspector::revision(m) == revision && m.operation_count() == 0;
        }
    } integer_factor_inspection;

} // namespace Test::Model

// STATISTICS: test-model
