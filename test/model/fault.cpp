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
#include <gecode/model.hh>
#include <gecode/model/records/automaton.hh>
#include <gecode/model/records/table.hh>
#include <gecode/model/records/arithmetic.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/print.hh>
#include <gecode/support/failpoint.hpp>

#include "test/test.hh"
#include "test/model/support.hh"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <span>
#include <sstream>
#include <string>
#include <vector>

namespace Test::ModelFault {

    using namespace Gecode;
    using ModelSupport::Compiled;
    using ModelSupport::Inspector;
    using Support::FailPoint::Phase;

    class Scope {
    public:
        Scope() {
            Support::FailPoint::reset();
        }
        ~Scope() {
            Support::FailPoint::reset();
        }
    };

    class RewritePassRollback : public Test::Base {
    public:
        RewritePassRollback() : Test::Base("Fault::Model::RewritePassRollback") {}
        bool
        run() override {
            Scope scope;
            Gecode::Model model;
            const auto x = model.int_var(0, 2);
            rel(model, 2 * x == 2);
            const auto revision = Inspector::revision(model);
            const auto identity = Inspector::identity(model);
            bool entered = false;
            unsigned int caught_after_entry = 0;
            ModelCompileOptions options;
            model_add_pass(options, "fault/replacement", ModelPassPlacement::before("aliasing"),
                           [&](ModelPassContext& context) {
                               const auto row = ModelSupport::int_linears(context)[0];
                               const auto value = context.int_expr(row.terms[0].variable());
                               try {
                                   context.replace(row.operation, [=, &entered](Gecode::Model& builder) {
                                       entered = true;
                                       const auto auxiliary = builder.int_aux(0, 2);
                                       rel(builder, Gecode::Model::IntExpr(auxiliary) == value);
                                       rel(builder, value == 1);
                                   });
                               } catch (const MemoryExhausted&) {
                                   if (entered)
                                       ++caught_after_entry;
                               }
                           });
            for (auto phase : {Phase::ModelCompilation, Phase::ModelConstruction}) {
                unsigned int failures = 0;
                bool succeeded = false;
                for (unsigned long long point = 0; point < 64; ++point) {
                    entered = false;
                    Support::FailPoint::fail_after(phase, point);
                    try {
                        const auto artifact = model.compile(options);
                        Support::FailPoint::reset();
                        auto root = artifact.root();
                        if (!failures || root->status() == SS_FAILED || root->var(x).val() != 1)
                            return false;
                        succeeded = true;
                        break;
                    } catch (const MemoryExhausted&) {
                        ++failures;
                        Support::FailPoint::reset();
                        if (Inspector::revision(model) != revision || Inspector::identity(model) != identity ||
                            model.operation_count() != 1)
                            return false;
                    }
                }
                if (!succeeded)
                    return false;
            }
            return caught_after_entry != 0;
        }
    } rewrite_pass_rollback;

    /// The observable size of a model under construction.
    struct Footprint {
        std::uint64_t revision;
        std::uint32_t identity;
        std::size_t operations, ints, bools, open_lists;
#ifdef GECODE_HAS_FLOAT_VARS
        std::size_t floats;
#endif
#ifdef GECODE_HAS_SET_VARS
        std::size_t sets;
#endif
        explicit Footprint(const Gecode::Model& model)
            : revision(Inspector::revision(model)), identity(Inspector::identity(model)),
              operations(model.operation_count()), ints(model.int_var_count()), bools(model.bool_var_count()),
              open_lists(Inspector::open_list_count(model))
#ifdef GECODE_HAS_FLOAT_VARS
              ,
              floats(model.float_var_count())
#endif
#ifdef GECODE_HAS_SET_VARS
              ,
              sets(model.set_var_count())
#endif
        {
        }
        bool
        operator==(const Footprint& f) const {
            return revision == f.revision && identity == f.identity && operations == f.operations && ints == f.ints &&
                   bools == f.bools && open_lists == f.open_lists
#ifdef GECODE_HAS_FLOAT_VARS
                   && floats == f.floats
#endif
#ifdef GECODE_HAS_SET_VARS
                   && sets == f.sets
#endif
                ;
        }
        bool
        operator!=(const Footprint& f) const {
            return !(*this == f);
        }
    };

    /// More injected failures than any post or compilation below reaches.
    const unsigned long long failure_limit = 100000;

    /// A post on the model it is given.
    using Post = std::function<void(Gecode::Model&)>;

    /**
     * One posting exercised by ConstructionRollback: \a prepare adds what
     * the post needs to a model and returns the post. With \a on_copy the
     * post runs on a copy that shares the record families of the prepared
     * model, which must stay unchanged.
     */
    struct Posting {
        const char* name;
        Post (*prepare)(Gecode::Model&);
        bool on_copy;
    };

    /**
     * Whether a posting fails without effect at every injected failure.
     *
     * For each phase, the driver makes failure 0, 1, ... the failing check
     * of the post until the post succeeds. After every failure the model
     * must keep its revision, identity, operation and variable counts and
     * still compile to the operations of a model that was only prepared.
     * The post must then add exactly one revision. Every post passes a
     * construction fault point; one that allocates nothing from the heap
     * succeeds at once in the heap phase.
     */
    class ConstructionRollback : public Test::Base {
        const Posting& posting;

        bool
        rolls_back(Phase phase) const {
            Gecode::Model reference;
            (void)posting.prepare(reference);
            const std::size_t compiled = reference.compile(ModelCompileLevel::Direct).operation_count();
            unsigned long long failures = 0;
            for (unsigned long long failure = 0; failure < failure_limit; ++failure) {
                Gecode::Model prepared;
                const Post post = posting.prepare(prepared);
                std::unique_ptr<Gecode::Model> copy(posting.on_copy ? new Gecode::Model(prepared) : nullptr);
                Gecode::Model& model = copy ? *copy : prepared;
                const Footprint before(model), source(prepared);
                Support::FailPoint::fail_after(phase, failure);
                try {
                    post(model);
                } catch (const MemoryExhausted&) {
                    Support::FailPoint::reset();
                    ++failures;
                    if (Footprint(model) != before || Footprint(prepared) != source ||
                        model.compile(ModelCompileLevel::Direct).operation_count() != compiled)
                        return false;
                    continue;
                }
                Support::FailPoint::reset();
                return (failures > 0 || phase == Phase::Heap) && Inspector::revision(model) == before.revision + 1 &&
                       (!copy || Footprint(prepared) == source);
            }
            return false;
        }

    public:
        explicit ConstructionRollback(const Posting& posting0)
            : Test::Base(std::string("Fault::Model::Rollback::") + posting0.name), posting(posting0) {}
        bool
        run() override {
            Scope scope;
            return rolls_back(Phase::ModelConstruction) && rolls_back(Phase::Heap);
        }
    };

    static const DFA&
    binary_dfa() {
        static const DFA dfa(0, {{0, 0, 0}, {0, 1, 1}, {1, 0, 0}}, {0, 1});
        return dfa;
    }

    /// Variables, kept and grouped variables, and relaxation sets.
    const Posting variable_postings[] = {
        {"IntVars", [](Gecode::Model&) -> Post { return [](Gecode::Model& m) { (void)m.int_vars(4, 0, 1); }; }, false},
        {"IntAuxs",
         [](Gecode::Model& m) -> Post {
             (void)m.int_vars(2, 0, 1);
             return [](Gecode::Model& m) { (void)m.int_auxs(3, 0, 2); };
         },
         false},
        {"BoolVars", [](Gecode::Model&) -> Post { return [](Gecode::Model& m) { (void)m.bool_vars(3); }; }, false},
        {"BoolAuxs",
         [](Gecode::Model& m) -> Post {
             (void)m.bool_var();
             return [](Gecode::Model& m) { (void)m.bool_auxs(2); };
         },
         false},
        {"Keep",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_aux(0, 1);
             return [x](Gecode::Model& m) { (void)m.keep(x); };
         },
         false},
        {"VariableGroup",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 1);
             return [x](Gecode::Model& m) { variable_group(m, "group", {{x[0], x[1]}}); };
         },
         false},
        {"RestartRelax",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 1);
             return [x](Gecode::Model& m) { restart_relax(m, {x[0], x[1]}); };
         },
         false},
    };

    /// Integer relations, linear constraints, expressions and arithmetic.
    const Posting int_postings[] = {
        {"ScalarRel",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 2);
             return [x](Gecode::Model& m) { rel(m, x[0] != x[1]); };
         },
         false},
        {"AffineRelWithBooleanViews",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(5, 0, 1);
             const BoolRef b = m.bool_var();
             return [x, b](Gecode::Model& m) { rel(m, x[0] + x[1] + x[2] + x[3] + x[4] + b == 3); };
         },
         false},
        {"ReifiedScalarRel",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 2);
             const BoolRef b = m.bool_var();
             return [x, b](Gecode::Model& m) { rel(m, x[0] == x[1], eqv(b)); };
         },
         false},
        {"ReifiedAffineRel",
         [](Gecode::Model& m) -> Post {
             const IntRef x = m.int_var(0, 2);
             const auto b = m.bool_vars(2);
             return [x, b](Gecode::Model& m) { rel(m, x + b[0] == 1, eqv(b[1])); };
         },
         false},
        // Enough terms that the pools grow beyond their first capacity.
        {"ReifiedManyTermRel",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(24, 0, 3);
             const auto b = m.bool_vars(3);
             return [x, b](Gecode::Model& m) {
                 Gecode::Model::IntExpr sum = b[0] + b[1];
                 for (IntRef v : x)
                     sum = std::move(sum) + v;
                 rel(m, sum == 7, eqv(b[2]));
             };
         },
         false},
        {"DirectLinear",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(6, 0, 2);
             return [x](Gecode::Model& m) {
                 linear(m, IntArgs({1, 2, -1, 0, 1, -1, -1}), {x[0], x[1], x[2], x[3], x[4], x[5], x[0]}, IRT_EQ, 0);
             };
         },
         false},
        {"WideLinear",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(20, 0, 1);
             return [x](Gecode::Model& m) { linear(m, x, IRT_LQ, 10); };
         },
         false},
        {"ReifiedDirectLinear",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(3, 0, 2);
             const BoolRef b = m.bool_var();
             return [x, b](Gecode::Model& m) { linear(m, IntArgs({1, 0, -1}), x, IRT_LQ, 0, eqv(b), IPL_DOM); };
         },
         false},
        {"BoolLinear",
         [](Gecode::Model& m) -> Post {
             const auto b = m.bool_vars(3);
             return [b](Gecode::Model& m) { linear(m, IntArgs({1, 2, 3}), {b[0], b[1], b[2]}, IRT_LQ, 4); };
         },
         false},
        {"AffineExpr",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 3);
             const BoolRef b = m.bool_var();
             return [x, b](Gecode::Model& m) { (void)expr(m, x[0] + 2 * x[1] + b); };
         },
         false},
        {"CompositeExpr",
         [](Gecode::Model& m) -> Post {
             const IntRef x = m.int_var(2, 2), y = m.int_var(3, 3);
             return [x, y](Gecode::Model& m) { (void)expr(m, abs(x * y - 8)); };
         },
         false},
        {"CompositeRel",
         [](Gecode::Model& m) -> Post {
             const IntRef x = m.int_var(2, 2), y = m.int_var(3, 3);
             return [x, y](Gecode::Model& m) { rel(m, abs(x * y - 8) == 2); };
         },
         false},
        {"IntIte",
         [](Gecode::Model& m) -> Post {
             const BoolRef b = m.bool_var();
             const auto x = m.int_vars(3, 0, 2);
             return [b, x](Gecode::Model& m) { ite(m, b, x[0], x[1], x[2]); };
         },
         false},
        {"IntArithmetic",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(3, -2, 2);
             return [x](Gecode::Model& m) { mult(m, x[0], x[1], x[2]); };
         },
         false},
        {"IntFactor",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(4, -2, 3);
             const BoolRef control = m.bool_var();
             return [x, control](Gecode::Model& m) {
                 product_mod(m, Gecode::Model::IntExprArgs{x[0], x[1]}, x[2], x[3], eqv(control));
             };
         },
         false},
        {"ReifiedDomain",
         [](Gecode::Model& m) -> Post {
             const IntRef x = m.int_var(-4, 4);
             const BoolRef control = m.bool_var();
             return [x, control](Gecode::Model& m) { dom(m, x, IntSet({-4, 0, 4}), eqv(control)); };
         },
         false},
    };

    /// Boolean expressions, relations, clauses and channels.
    const Posting bool_postings[] = {
        {"BoolExpr",
         [](Gecode::Model& m) -> Post {
             const BoolRef a = m.bool_var();
             const auto b = m.bool_aux();
             return [a, b](Gecode::Model& m) { (void)expr(m, !(a && b)); };
         },
         false},
        {"BoolRelation",
         [](Gecode::Model& m) -> Post {
             const auto b = m.bool_vars(3);
             return [b](Gecode::Model& m) { rel(m, b[0], IRT_LT, b[1], eqv(b[2])); };
         },
         false},
        {"BoolConnective",
         [](Gecode::Model& m) -> Post {
             const auto b = m.bool_vars(3);
             return [b](Gecode::Model& m) { rel(m, b[0], BOT_XOR, b[1], b[2]); };
         },
         false},
        {"BoolAggregate",
         [](Gecode::Model& m) -> Post {
             const auto b = m.bool_vars(3);
             return [b](Gecode::Model& m) { rel(m, BOT_OR, b, b[0]); };
         },
         false},
        {"BoolClause",
         [](Gecode::Model& m) -> Post {
             const auto b = m.bool_vars(3);
             return [b](Gecode::Model& m) {
                 flatzinc_bool_clause(m, {b[0], FlatZincBool::constant(false)}, {b[1]}, eqv(b[2]));
             };
         },
         false},
        {"Clause",
         [](Gecode::Model& m) -> Post {
             const auto b = m.bool_vars(3);
             return [b](Gecode::Model& m) { clause(m, BOT_OR, {b[0], b[1]}, {b[2]}, 1); };
         },
         false},
        {"BoolChannel",
         [](Gecode::Model& m) -> Post {
             const BoolRef b = m.bool_var();
             const IntRef x = m.int_var(0, 1);
             return [b, x](Gecode::Model& m) { channel(m, b, x); };
         },
         false},
        {"BoolIte",
         [](Gecode::Model& m) -> Post {
             const auto b = m.bool_vars(4);
             return [b](Gecode::Model& m) { ite(m, b[0], b[1], b[2], b[3]); };
         },
         false},
    };

    /// Integer globals: counting, ordering, channels, graphs, flows and distances.
    const Posting global_postings[] = {
        {"Distinct",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(3, 0, 2);
             return [x](Gecode::Model& m) { distinct(m, {x[0], x[1], x[2]}); };
         },
         false},
        {"AllDifferentExcept",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(3, 0, 2);
             return [x](Gecode::Model& m) { distinct(m, {x[0], x[1], x[2]}, IntSet({0, 2})); };
         },
         false},
        {"OptionalDistinct",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 2);
             const auto p = m.bool_vars(3);
             return [x, p](Gecode::Model& m) { distinct(m, {{x[0], p[0]}, {x[0], p[1]}, {x[1], p[2]}}); };
         },
         false},
        {"CountMatches",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 2);
             const IntRef n = m.int_var(0, 2);
             return [x, n](Gecode::Model& m) { count(m, {x[0], x[1]}, IntArgs({0, 1}), IRT_EQ, n); };
         },
         false},
        {"SortedPermutation",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 2), y = m.int_vars(2, 0, 2), z = m.int_vars(2, 0, 1);
             return [x, y, z](Gecode::Model& m) { sorted(m, {x[0], x[1]}, {y[0], y[1]}, {z[0], z[1]}); };
         },
         false},
        {"GlobalCardinality",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(3, 0, 2);
             const IntRef n = m.int_var(0, 3);
             return [x, n](Gecode::Model& m) { gecode_global_cardinality(m, {x[0], x[1], x[2]}, IntArgs({1}), {n}); };
         },
         false},
        {"IntSequence",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(4, 0, 3);
             return [x](Gecode::Model& m) { sequence(m, {x[0], x[1], x[2], x[3]}, IntSet(1, 2), 2, 0, 2); };
         },
         false},
        {"BoolSequence",
         [](Gecode::Model& m) -> Post {
             const auto b = m.bool_vars(4);
             return [b](Gecode::Model& m) { sequence(m, {b[0], b[1], b[2], b[3]}, IntSet(1, 1), 2, 0, 1); };
         },
         false},
        {"Precede",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(4, 0, 3);
             return [x](Gecode::Model& m) { precede(m, {x[0], x[1], x[2], x[3]}, IntArgs({1, 2, 3})); };
         },
         false},
        {"Extrema",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 2);
             const auto present = m.bool_vars(2);
             const IntRef result = m.int_var(0, 2);
             return [x, present, result](Gecode::Model& m) {
                 min(m, std::vector<Gecode::Model::OptionalIntExpr>{{x[0], present[0]}, {x[1], present[1]}}, result);
             };
         },
         false},
        {"Order",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(3, 0, 2);
             return [x](Gecode::Model& m) { rel(m, {x[0], x[1], x[2]}, IRT_LQ); };
         },
         false},
        {"SortBy",
         [](Gecode::Model& m) -> Post {
             const auto values = m.int_vars(3, 0, 2), keys = m.int_vars(3, 0, 2), result = m.int_vars(3, 0, 2);
             return [values, keys, result](Gecode::Model& m) {
                 sort_by(m, {values[0], values[1], values[2]}, {keys[0], keys[1], keys[2]},
                         {result[0], result[1], result[2]});
             };
         },
         false},
        {"Symmetry",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 1);
             return [x](Gecode::Model& m) { var_perm_sym(m, {x[0], x[1]}, {0, 1, 1, 0}, 2); };
         },
         false},
        {"ArrayChannel",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(4, 0, 3), y = m.int_vars(4, 0, 3);
             return [x, y](Gecode::Model& m) {
                 channel(m, std::vector<IntRef>(x.begin(), x.end()), std::vector<IntRef>(y.begin(), y.end()));
             };
         },
         false},
        {"BooleanArrayChannel",
         [](Gecode::Model& m) -> Post {
             const auto b = m.bool_vars(4);
             const IntRef x = m.int_var(0, 3);
             return [b, x](Gecode::Model& m) { channel(m, std::vector<BoolRef>(b.begin(), b.end()), x); };
         },
         false},
        {"ArrayUpdate",
         [](Gecode::Model& m) -> Post {
             const IntRef a = m.int_var(1, 1), p = m.int_var(1, 1), v = m.int_var(2, 2), o = m.int_var(2, 2);
             return [a, p, v, o](Gecode::Model& m) { write(m, 1, {a}, p, v, {o}); };
         },
         false},
        {"CircuitWithCosts",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(4, 0, 3);
             const IntRef cost = m.int_var(0, 20);
             return [x, cost](Gecode::Model& m) {
                 circuit(m, IntArgs({0, 1, 2, 3, 1, 0, 3, 2, 2, 3, 0, 1, 3, 2, 1, 0}), 0, {x[0], x[1], x[2], x[3]},
                         cost);
             };
         },
         false},
        {"InterDistance",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(3, 0, 6);
             const IntRef p = m.int_var(0, 3);
             return [x, p](Gecode::Model& m) { inter_distance(m, {x[0], x[1], x[2]}, p); };
         },
         false},
        {"MinimumDistance",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(3, 0, 2);
             const IntRef z = m.int_var(0, 4);
             const IntDistance d(3, IntArgs({0, 1, 2, 1, 0, 1, 2, 1, 0}));
             return [x, z, d](Gecode::Model& m) {
                 minimum_distance(m, {x[0], x[1], x[2]}, z, d, IntArgs({0, 1, 0, 1, 0, 0, 0, 0, 0}));
             };
         },
         false},
        {"NetworkFlowCost",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(3, 0, 3);
             const IntRef cost = m.int_var(0, 30);
             return [x, cost](Gecode::Model& m) {
                 network_flow_cost(m, IntArgs({1, 1, 2}), IntArgs({2, 3, 3}), IntArgs({2, 0, -2}), IntArgs({1, 2, 3}),
                                   x, cost);
             };
         },
         false},
    };

    /// Automata, tables and element constraints.
    const Posting extensional_postings[] = {
        {"Extensional",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(3, 0, 1);
             return [x](Gecode::Model& m) { extensional(m, x, binary_dfa()); };
         },
         false},
        {"ExtensionalOnCopy",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(3, 0, 1);
             extensional(m, x, binary_dfa());
             return [x](Gecode::Model& m) { extensional(m, x, binary_dfa(), IPL_DOM); };
         },
         true},
        {"CostRegular",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(3, 0, 1);
             const IntRef total = m.int_var(0, 20);
             return [x, total](Gecode::Model& m) {
                 cost_regular(m, {x[0], x[1], x[2]}, 2, 2, IntArgs({1, 2, 2, 1}), 1, IntSet({2}), IntArgs({1, 3, 2, 4}),
                              total);
             };
         },
         false},
        {"Element",
         [](Gecode::Model& m) -> Post {
             const IntRef selector = m.int_var(0, 2), result = m.int_var(1, 3);
             return [selector, result](Gecode::Model& m) { element(m, IntArgs({1, 2, 3}), selector, result); };
         },
         false},
        {"Table",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 2);
             const auto p = m.bool_vars(2);
             const BoolRef guard = m.bool_var(1, 1);
             return [x, p, guard](Gecode::Model& m) {
                 TupleSet tuples(2);
                 tuples.add(IntArgs({0, 1})).add(IntArgs({2, 2}));
                 tuples.finalize();
                 extensional(m, std::vector<Gecode::Model::OptionalIntExpr>{{x[0], p[0]}, {x[1], p[1]}}, tuples, guard);
             };
         },
         false},
    };

    /// Scheduling and packing.
    const Posting scheduling_postings[] = {
        {"UnaryOptional",
         [](Gecode::Model& m) -> Post {
             const auto starts = m.int_vars(3, 0, 6);
             const auto present = m.bool_vars(3);
             return [starts, present](Gecode::Model& m) {
                 unary(m, {starts[0], starts[1], starts[2]}, IntArgs({2, 2, 2}), {present[0], present[1], present[2]});
             };
         },
         false},
        {"Cumulatives",
         [](Gecode::Model& m) -> Post {
             const auto s = m.int_vars(2, 0, 4), d = m.int_vars(2, 1, 2), u = m.int_vars(2, -1, 2),
                        machine = m.int_vars(2, 0, 1);
             const auto q = m.bool_vars(2);
             return [s, d, u, machine, q](Gecode::Model& m) {
                 cumulatives(m, {machine[0], machine[1]}, {s[0], s[1]}, {d[0], d[1]}, {u[0], u[1]}, IntArgs({3, 4}),
                             true, {q[0], q[1]});
             };
         },
         false},
        {"Rectangles",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 2), y = m.int_vars(2, 0, 1);
             return [x, y](Gecode::Model& m) {
                 diffn_nonstrict(m, {x[0], x[1]}, IntArgs({0, 2}), {y[0], y[1]}, IntArgs({1, 1}));
             };
         },
         false},
        {"ExplicitEndCumulative",
         [](Gecode::Model& m) -> Post {
             const auto s = m.int_vars(2, 0, 4), d = m.int_vars(2, 1, 2), e = m.int_vars(2, 1, 6);
             const IntRef c = m.int_var(1, 3);
             const auto q = m.bool_vars(2);
             return [s, d, e, c, q](Gecode::Model& m) {
                 cumulative(m, c, {s[0], s[1]}, {d[0], d[1]}, {e[0], e[1]}, IntArgs({1, 2}), {q[0], q[1]});
             };
         },
         false},
        {"ExplicitEndCumulatives",
         [](Gecode::Model& m) -> Post {
             const auto s = m.int_vars(2, 0, 4), d = m.int_vars(2, 1, 2), e = m.int_vars(2, 1, 6),
                        u = m.int_vars(2, -1, 2), machine = m.int_vars(2, 0, 1);
             return [s, d, e, u, machine](Gecode::Model& m) {
                 cumulatives(m, {machine[0], machine[1]}, {s[0], s[1]}, {d[0], d[1]}, {e[0], e[1]}, {u[0], u[1]},
                             IntArgs({3, 4}), true);
             };
         },
         false},
        {"ExplicitEndRectangles",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 2), w = m.int_vars(2, 0, 2), xe = m.int_vars(2, 0, 4),
                        y = m.int_vars(2, 0, 1), h = m.int_vars(2, 1, 1), ye = m.int_vars(2, 1, 2);
             const auto q = m.bool_vars(2);
             return [=](Gecode::Model& m) {
                 no_overlap(m, {x[0], x[1]}, {w[0], w[1]}, {xe[0], xe[1]}, {y[0], y[1]}, {h[0], h[1]}, {ye[0], ye[1]},
                            {q[0], q[1]});
             };
         },
         false},
        {"Span",
         [](Gecode::Model& m) -> Post {
             const IntRef start = m.int_var(0, 5), duration = m.int_var(0, 5);
             const auto starts = m.int_vars(2, 0, 5), durations = m.int_vars(2, 1, 2);
             const BoolRef present = m.bool_var();
             const auto presents = m.bool_vars(2);
             return [=](Gecode::Model& m) {
                 span(m, {start, present}, duration, {{starts[0], presents[0]}, {starts[1], presents[1]}},
                      {durations[0], durations[1]});
             };
         },
         false},
        {"BinPacking",
         [](Gecode::Model& m) -> Post {
             const IntRef load = m.int_var(0, 3), bin = m.int_var(0, 0);
             return
                 [load, bin](Gecode::Model& m) { (void)bin_packing(m, 1, {load}, {bin}, IntArgs({2}), IntArgs({3})); };
         },
         false},
        {"BinPackingAssign",
         [](Gecode::Model& m) -> Post {
             const IntRef load = m.int_var(0, 3), bin = m.int_var(0, 0);
             const auto conflicts = bin_packing(m, 1, {load}, {bin}, IntArgs({2}), IntArgs({3}));
             return [conflicts](Gecode::Model& m) { assign(m, conflicts, INT_ASSIGN_MIN()); };
         },
         false},
        {"OptionalBinPacking",
         [](Gecode::Model& m) -> Post {
             const IntRef load = m.int_var(2, 2), bin = m.int_var(0, 0);
             const BoolRef present = m.bool_var(1, 1);
             return [load, bin, present](Gecode::Model& m) { bin_packing(m, {load}, {bin}, IntArgs({2}), {present}); };
         },
         false},
    };

    /// Custom propagators and output.
    const Posting custom_postings[] = {
        {"CustomPropagator",
         [](Gecode::Model& m) -> Post {
             const IntRef x = m.int_var(0, 1);
             const BoolRef b = m.bool_var();
             return [x, b](Gecode::Model& m) {
                 post(m, "fault-custom", {{x}, {b}}, ModelPropagatorCallback([](ModelPropagatorContext&) {}));
             };
         },
         false},
        {"CustomPropagatorOnCopy",
         [](Gecode::Model& m) -> Post {
             const IntRef x = m.int_var(0, 1);
             const BoolRef b = m.bool_var();
             post(m, "existing-custom", {{x}}, ModelPropagatorCallback([](ModelPropagatorContext&) {}));
             return [x, b](Gecode::Model& m) {
                 post(m, "fault-custom", {{x}, {b}}, ModelPropagatorCallback([](ModelPropagatorContext&) {}));
             };
         },
         true},
        {"Trace",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 1);
             return [x](Gecode::Model& m) { trace(m, x, TE_INIT); };
         },
         false},
        {"TraceOnCopy",
         [](Gecode::Model& m) -> Post {
             const auto b = m.bool_vars(2);
             trace(m, b, TE_PRUNE);
             trace(m, TE_COMMIT);
             return [b](Gecode::Model& m) { trace(m, b, TE_FIX); };
         },
         true},
        {"GeneralTrace", [](Gecode::Model&) -> Post { return [](Gecode::Model& m) { trace(m, TE_POST); }; }, false},
#ifdef GECODE_HAS_FLOAT_VARS
        {"FloatTrace",
         [](Gecode::Model& m) -> Post {
             const auto f = m.float_vars(2, 0, 1);
             return [f](Gecode::Model& m) { trace(m, f, TE_INIT); };
         },
         false},
#endif
#ifdef GECODE_HAS_SET_VARS
        {"SetTrace",
         [](Gecode::Model& m) -> Post {
             const auto s = m.set_vars(2, IntSet::empty, IntSet(1, 2));
             return [s](Gecode::Model& m) { trace(m, s, TE_INIT); };
         },
         false},
#endif
        {"OutputText", [](Gecode::Model&) -> Post { return [](Gecode::Model& m) { output_text(m, "fault"); }; }, false},
        {"OutputCallback",
         [](Gecode::Model& m) -> Post {
             const IntRef x = m.int_var(0, 1);
             const BoolRef b = m.bool_var();
             return [x, b](Gecode::Model& m) {
                 output_callback(m, "fault-output", {{x}, {b}}, [](ModelOutputContext&) {});
             };
         },
         false},
        {"OutputMatrixOnCopy",
         [](Gecode::Model& m) -> Post {
             const auto values = m.int_vars(4, 1, 1);
             ModelOutputFormat format;
             format.separator = std::string(40, '-');
             output(m, m.matrix(values, 2, 2), format);
             return [values, format](Gecode::Model& m) { output(m, m.matrix(values, 2, 2), format); };
         },
         true},
    };

    /// Copy position \a i of \a x into position \a i of \a tiles.
    static void
    copy_position(Space& home, OpenIntRefList tiles, OpenIntVarList x, int i) {
        OpenIntVarList copy = static_cast<ModelSpace&>(home).var(tiles);
        copy.materialize(home, i + 1);
        if (!home.failed())
            rel(home, copy[i], IRT_EQ, x[i]);
    }

    /// Whether position \a i is even.
    static bool
    even_position(const Space&, IntVar, int i) {
        return i % 2 == 0;
    }

    /// Return the domain 0..1 for every position.
    static IntSet
    unit_domain(int) {
        return IntSet(0, 1);
    }

    /// Return a variable with domain 0..1 for every position.
    static IntVar
    unit_factory(Space& home, int) {
        return IntVar(home, 0, 1);
    }

    /// Return a Boolean variable for every position.
    static BoolVar
    bool_factory(Space& home, int) {
        return BoolVar(home, 0, 1);
    }

    /// Exclude 1 at position 1 of \a x.
    static void
    exclude_one(Space& home, OpenVarList<IntVar> x, int i) {
        if (i == 1)
            rel(home, x[i], IRT_NQ, 1);
    }

    /// Exclude 1 at position 1 of \a x.
    static void
    exclude_bool_one(Space& home, OpenVarList<BoolVar> x, int i) {
        if (i == 1)
            rel(home, x[i], IRT_EQ, 0);
    }

    /// Open lists and their postings.
    const Posting open_list_postings[] = {
        {"OpenIntListFull", [](Gecode::Model&) -> Post { return [](Gecode::Model& m) { (void)m.open_int_list(2); }; },
         false},
        {"OpenIntListDomain",
         [](Gecode::Model&) -> Post {
             return [](Gecode::Model& m) { (void)m.open_int_list(OpenIntVarList::Domain(&unit_domain), 2); };
         },
         false},
        {"OpenIntListDomainTransition",
         [](Gecode::Model&) -> Post {
             return
                 [](Gecode::Model& m) { (void)m.open_int_list(OpenIntVarList::Domain(&unit_domain), &exclude_one, 2); };
         },
         false},
        {"OpenIntListFactory",
         [](Gecode::Model&) -> Post {
             return [](Gecode::Model& m) { (void)m.open_int_list(OpenIntVarList::Factory(&unit_factory), 2); };
         },
         false},
        {"OpenIntListFactoryTransition",
         [](Gecode::Model&) -> Post {
             return [](Gecode::Model& m) {
                 (void)m.open_int_list(OpenIntVarList::Factory(&unit_factory), &exclude_one, 2);
             };
         },
         false},
        {"OpenBoolList", [](Gecode::Model&) -> Post { return [](Gecode::Model& m) { (void)m.open_bool_list(2); }; },
         false},
        {"OpenBoolListTransition",
         [](Gecode::Model&) -> Post { return [](Gecode::Model& m) { (void)m.open_bool_list(&exclude_bool_one, 2); }; },
         false},
        {"OpenBoolListFactory",
         [](Gecode::Model&) -> Post {
             return [](Gecode::Model& m) { (void)m.open_bool_list(OpenBoolVarList::Factory(&bool_factory), 2); };
         },
         false},
        {"OpenBoolListFactoryTransition",
         [](Gecode::Model&) -> Post {
             return [](Gecode::Model& m) {
                 (void)m.open_bool_list(OpenBoolVarList::Factory(&bool_factory), &exclude_bool_one, 2);
             };
         },
         false},
        {"OpenListRel",
         [](Gecode::Model& m) -> Post {
             const OpenIntRefList x = m.open_int_list(IntSet(0, 1), 2);
             return [x](Gecode::Model& m) { rel(m, x, IRT_LQ); };
         },
         false},
        {"OpenListPrecedePair",
         [](Gecode::Model& m) -> Post {
             const OpenIntRefList x = m.open_int_list(IntSet(0, 1), 2);
             return [x](Gecode::Model& m) { precede(m, x, 0, 1); };
         },
         false},
        {"OpenListPrecedeValues",
         [](Gecode::Model& m) -> Post {
             const OpenIntRefList x = m.open_int_list(IntSet(0, 2), 3);
             return [x](Gecode::Model& m) { precede(m, x, IntArgs({0, 1, 2})); };
         },
         false},
        {"OpenListSequence",
         [](Gecode::Model& m) -> Post {
             const OpenIntRefList x = m.open_int_list(IntSet(0, 1), 3);
             return [x](Gecode::Model& m) { sequence(m, x, IntSet(1, 1), 2, 0, 1); };
         },
         false},
        {"OpenListSlidingSum",
         [](Gecode::Model& m) -> Post {
             const OpenIntRefList x = m.open_int_list(IntSet(0, 1), 3);
             return [x](Gecode::Model& m) { sliding_sum(m, x, 2, 0, 1); };
         },
         false},
        {"OpenListMin",
         [](Gecode::Model& m) -> Post {
             const OpenIntRefList x = m.open_int_list(IntSet(0, 1), 2);
             const IntRef y = m.int_var(0, 1);
             return [x, y](Gecode::Model& m) { min(m, x, y); };
         },
         false},
        {"OpenListMax",
         [](Gecode::Model& m) -> Post {
             const OpenIntRefList x = m.open_int_list(IntSet(0, 1), 2);
             const IntRef y = m.int_var(0, 1);
             return [x, y](Gecode::Model& m) { max(m, x, y); };
         },
         false},
        {"OpenListDefaultBranch",
         [](Gecode::Model& m) -> Post {
             const OpenIntRefList x = m.open_int_list(IntSet(0, 1), 2);
             return [x](Gecode::Model& m) { branch(m, x); };
         },
         false},
        {"OpenBoolListExtensional",
         [](Gecode::Model& m) -> Post {
             const OpenBoolRefList x = m.open_bool_list(3);
             return [x](Gecode::Model& m) { extensional(m, x, binary_dfa()); };
         },
         false},
        {"OpenBoolListBranch",
         [](Gecode::Model& m) -> Post {
             const OpenBoolRefList x = m.open_bool_list(2);
             return [x](Gecode::Model& m) { branch(m, x, BOOL_VAR_NONE(), BOOL_VAL_MAX()); };
         },
         false},
        {"OpenBoolListDefaultBranch",
         [](Gecode::Model& m) -> Post {
             const OpenBoolRefList x = m.open_bool_list(2);
             return [x](Gecode::Model& m) { branch(m, x); };
         },
         false},
        {"OpenBoolListOutput",
         [](Gecode::Model& m) -> Post {
             const OpenBoolRefList x = m.open_bool_list(2);
             return [x](Gecode::Model& m) { output(m, x); };
         },
         false},
        {"OpenIntList",
         [](Gecode::Model&) -> Post { return [](Gecode::Model& m) { (void)m.open_int_list(IntSet(0, 1), 2); }; },
         false},
        {"OpenIntListTransition",
         [](Gecode::Model& m) -> Post {
             const OpenIntRefList tiles = m.open_int_list(IntSet(0, 1), 2);
             return [tiles](Gecode::Model& m) {
                 (void)m.open_int_list(
                     IntSet(0, 1), [tiles](Space& home, OpenIntVarList x, int i) { copy_position(home, tiles, x, i); },
                     2);
             };
         },
         false},
        {"OpenListDistinct",
         [](Gecode::Model& m) -> Post {
             const OpenIntRefList x = m.open_int_list(IntSet(0, 1), 2);
             return [x](Gecode::Model& m) { distinct(m, x); };
         },
         false},
        {"OpenListDistinctOnCopy",
         [](Gecode::Model& m) -> Post {
             const OpenIntRefList x = m.open_int_list(IntSet(0, 1), 2);
             distinct(m, x);
             return [x](Gecode::Model& m) { distinct(m, x, IPL_DOM); };
         },
         true},
        {"OpenListExtensional",
         [](Gecode::Model& m) -> Post {
             const OpenIntRefList x = m.open_int_list(IntSet(0, 1), 3);
             return [x](Gecode::Model& m) { extensional(m, x, binary_dfa()); };
         },
         false},
        {"OpenListBranch",
         [](Gecode::Model& m) -> Post {
             const OpenIntRefList x = m.open_int_list(IntSet(0, 1), 2);
             return [x](Gecode::Model& m) {
                 branch(m, x, INT_VAR_NONE(), INT_VAL([](const Space&, IntVar y, int) { return y.max(); }),
                        &even_position);
             };
         },
         false},
        {"OpenListOutput",
         [](Gecode::Model& m) -> Post {
             const OpenIntRefList x = m.open_int_list(IntSet(0, 1), 2);
             return [x](Gecode::Model& m) { output(m, x); };
         },
         false},
    };

    /// Objectives and branchings.
    const Posting search_postings[] = {
        {"MinimizeAffine",
         [](Gecode::Model& m) -> Post {
             const IntRef x = m.int_var(0, 2);
             const BoolRef b = m.bool_var();
             return [x, b](Gecode::Model& m) { minimize(m, 2 * x + b + 1); };
         },
         false},
        {"MinimizeLexicographic",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 2);
             const BoolRef b = m.bool_var();
             return [x, b](Gecode::Model& m) { minimize(m, std::vector<Gecode::Model::IntExpr>{x[0] + b, x[1]}); };
         },
         false},
        {"MinimizeComposite",
         [](Gecode::Model& m) -> Post {
             const IntRef x = m.int_var(0, 2), y = m.int_var(0, 2);
             return [x, y](Gecode::Model& m) { minimize(m, abs(x * y - 2)); };
         },
         false},
        {"IntBranch",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 2);
             return [x](Gecode::Model& m) { branch(m, x, INT_VAR_ACTION_MAX(0.9), INT_VAL_MIN()); };
         },
         false},
        {"BoolBranch",
         [](Gecode::Model& m) -> Post {
             const auto b = m.bool_vars(2);
             branch(m, {b[0]}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
             return [b](Gecode::Model& m) { branch(m, b, BOOL_VAR_ACTION_MAX(0.9), BOOL_VAL_MIN()); };
         },
         false},
        {"IntBranchFunctions",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(2, 0, 2);
             branch(m, x, INT_VAR_NONE(), INT_VAL([](const Space&, IntVar v, int) { return v.min(); }));
             branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
             return [x](Gecode::Model& m) {
                 branch(m, x,
                        INT_VAR_MERIT_MAX([](const Space&, IntVar v, int) { return static_cast<double>(v.size()); }),
                        INT_VAL_MIN(), [](const Space&, IntVar, int i) { return i != 1; });
             };
         },
         true},
        {"BoolBranchFunctions",
         [](Gecode::Model& m) -> Post {
             const auto b = m.bool_vars(2);
             branch(m, b, BOOL_VAR_NONE(), BOOL_VAL([](const Space&, BoolVar, int) { return 1; }));
             branch(m, b, BOOL_VAR_ACTION_MAX(0.9), BOOL_VAL_MIN());
             return [b](Gecode::Model& m) {
                 branch(m, b, BOOL_VAR_MERIT_MIN([](const Space&, BoolVar, int i) { return static_cast<double>(i); }),
                        BOOL_VAL_MIN(), nullptr,
                        [](const Space&, const Brancher&, unsigned int, BoolVar, int, const int&, std::ostream&) {});
             };
         },
         true},
        {"IntBranchSymmetries",
         [](Gecode::Model& m) -> Post {
             const auto x = m.int_vars(4, 0, 2);
             branch(m, x, INT_VAR_NONE(), INT_VAL_MIN(), {values_reflect(x[0])});
             branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
             return [x](Gecode::Model& m) {
                 branch(m, x, INT_VAR_SIZE_MIN(), INT_VAL_MIN(),
                        {rows_interchange(m.matrix(x, 2, 2)), value_symmetry(IntArgs({0, 1}))});
             };
         },
         true},
        {"BoolBranchSymmetries",
         [](Gecode::Model& m) -> Post {
             const auto b = m.bool_vars(3);
             branch(m, b, BOOL_VAR_NONE(), BOOL_VAL_MIN(), {variable_symmetry(b)});
             return [b](Gecode::Model& m) {
                 branch(m, b, BOOL_VAR_NONE(), BOOL_VAL_MAX(), {variable_sequence_symmetry(b, 1)});
             };
         },
         true},
    };

#ifdef GECODE_HAS_FLOAT_VARS
    /// Float variables, constraints, objectives and branchings.
    const Posting float_postings[] = {
        {"FloatVars", [](Gecode::Model&) -> Post { return [](Gecode::Model& m) { (void)m.float_vars(3, 0.0, 1.0); }; },
         false},
        {"FloatVariableIte",
         [](Gecode::Model& m) -> Post {
             const BoolRef b = m.bool_var();
             const auto x = m.float_vars(3, 0.0, 1.0);
             return [b, x](Gecode::Model& m) { ite(m, b, x[0], x[1], x[2]); };
         },
         false},
        {"FloatAuxs",
         [](Gecode::Model& m) -> Post {
             (void)m.float_var(0.0, 1.0);
             return [](Gecode::Model& m) { (void)m.float_auxs(2, 0.0, 1.0); };
         },
         false},
        {"FloatExpr",
         [](Gecode::Model& m) -> Post {
             const FloatRef x = m.float_var(1.0, 2.0), y = m.float_var(1.0, 2.0);
             return [x, y](Gecode::Model& m) { (void)expr(m, x * y + FloatVal(0.5)); };
         },
         false},
        {"FloatCompositeRel",
         [](Gecode::Model& m) -> Post {
             const FloatRef x = m.float_var(1.0, 2.0), y = m.float_var(1.0, 2.0);
             return [x, y](Gecode::Model& m) { rel(m, x * y + FloatVal(0.5) == FloatVal(2.5)); };
         },
         false},
        {"FloatReifiedLinear",
         [](Gecode::Model& m) -> Post {
             const BoolRef control = m.bool_var();
             const auto x = m.float_vars(2, 0.0, 2.0);
             return [control, x](Gecode::Model& m) {
                 FloatValArgs coefficients(2);
                 coefficients[0] = 1.0;
                 coefficients[1] = -1.0;
                 linear(m, coefficients, {x[0], x[1]}, FRT_EQ, 0.0, eqv(control));
             };
         },
         false},
        {"FloatMult",
         [](Gecode::Model& m) -> Post {
             const auto x = m.float_vars(3, -2.0, 2.0);
             return [x](Gecode::Model& m) { mult(m, x[0], x[1], x[2]); };
         },
         false},
        {"FloatPow",
         [](Gecode::Model& m) -> Post {
             const FloatRef x = m.float_var(-3.0, -3.0), y = m.float_var(-27.0, -27.0);
             return [x, y](Gecode::Model& m) { pow(m, x, 3, y); };
         },
         false},
        {"FloatChannel",
         [](Gecode::Model& m) -> Post {
             const IntRef x = m.int_var(0, 2);
             const FloatRef f = m.float_var(0.0, 2.0);
             return [x, f](Gecode::Model& m) { channel(m, x, f); };
         },
         false},
        {"FloatElement",
         [](Gecode::Model& m) -> Post {
             const IntRef index = m.int_var(-4, -4);
             const auto values = m.float_vars(2, 0.0, 2.0);
             const FloatRef result = m.float_var(0.0, 2.0);
             const BoolRef absent = m.bool_var(0, 0), present = m.bool_var(1, 1);
             return [=](Gecode::Model& m) {
                 element(m, std::vector<Gecode::Model::OptionalFloatExpr>{{values[0], absent}, {values[1], present}},
                         index, -5, result);
             };
         },
         false},
        {"FloatArgSort",
         [](Gecode::Model& m) -> Post {
             const auto values = m.float_vars(3, 0.0, 2.0);
             const auto permutation = m.int_vars(3, -1, 1);
             return [values, permutation](Gecode::Model& m) {
                 arg_sort(m, -1, {values[0], values[1], values[2]}, {permutation[0], permutation[1], permutation[2]});
             };
         },
         false},
        {"FloatBranch",
         [](Gecode::Model& m) -> Post {
             const auto x = m.float_vars(2, 0.0, 1.0);
             return [x](Gecode::Model& m) {
                 branch(m, {x[0], x[1]}, TieBreak<FloatVarBranch>(FLOAT_VAR_AFC_SIZE_MAX(0.9)), FLOAT_VAL_SPLIT_MIN());
             };
         },
         false},
        {"FloatPiecewise",
         [](Gecode::Model& m) -> Post {
             const FloatRef x = m.float_var(1.0, 1.0), y = m.float_var(2.0, 2.0);
             return [x, y](Gecode::Model& m) {
                 FloatValArgs xs(3), ys(3);
                 xs[0] = 0;
                 xs[1] = 1;
                 xs[2] = 3;
                 ys[0] = 0;
                 ys[1] = 2;
                 ys[2] = 1;
                 piecewise_linear(m, x, y, xs, ys);
             };
         },
         false},
        {"FloatIte",
         [](Gecode::Model& m) -> Post {
             const BoolRef yes = m.bool_var(1, 1);
             const FloatRef y = m.float_var(2.0, 2.0);
             return [yes, y](Gecode::Model& m) {
                 FloatValArgs branches(2);
                 branches[0] = 2;
                 branches[1] = 7;
                 ite(m, {yes, yes}, branches, y);
             };
         },
         false},
        {"FloatNeural",
         [](Gecode::Model& m) -> Post {
             const FloatRef x = m.float_var(1, 1), y = m.float_var(1, 1);
             return [x, y](Gecode::Model& m) {
                 IntArgs ids(1), first(2), parents(1);
                 FloatValArgs bias(2), weights(1);
                 ids[0] = 0;
                 first[0] = 0;
                 first[1] = 0;
                 parents[0] = 0;
                 bias[0] = 0;
                 bias[1] = 0;
                 weights[0] = 1;
                 neural_net(m, {x}, ids, {y}, IntArgs({1}), bias, weights, parents, first, ModelNeuronType::Linear);
             };
         },
         false},
        {"MinimizeFloat",
         [](Gecode::Model& m) -> Post {
             const FloatRef x = m.float_var(0.0, 1.0);
             return [x](Gecode::Model& m) { minimize(m, x); };
         },
         false},
#ifdef GECODE_HAS_MPFR
        {"FloatExp",
         [](Gecode::Model& m) -> Post {
             const FloatRef x = m.float_var(0.0, 0.0), y = m.float_var(1.0, 1.0);
             return [x, y](Gecode::Model& m) { exp(m, x, y); };
         },
         false},
#endif
    };
#endif

#ifdef GECODE_HAS_SET_VARS
    /// Set variables, constraints and branchings.
    const Posting set_postings[] = {
        {"SetVars",
         [](Gecode::Model&) -> Post {
             return [](Gecode::Model& m) { (void)m.set_vars(2, IntSet(1, 1), IntSet(1, 3)); };
         },
         false},
        {"SetAuxs",
         [](Gecode::Model& m) -> Post {
             (void)m.set_var(1, 2);
             return [](Gecode::Model& m) { (void)m.set_auxs(2, IntSet::empty, IntSet(1, 3)); };
         },
         false},
        {"SetRelation",
         [](Gecode::Model& m) -> Post {
             const SetRef a = m.set_var(1, 2), b = m.set_var(1, 2);
             return [a, b](Gecode::Model& m) { rel(m, a, SRT_EQ, b); };
         },
         false},
        {"SetExpr",
         [](Gecode::Model& m) -> Post {
             const SetRef a = m.set_var(1, 2), b = m.set_var(2, 3);
             return [a, b](Gecode::Model& m) { (void)expr(m, Gecode::Model::SetExpr(a) | b); };
         },
         false},
        {"SetAlgebra",
         [](Gecode::Model& m) -> Post {
             const SetRef a = m.set_var(IntSet(1, 1), IntSet(1, 1)), b = m.set_var(IntSet(2, 2), IntSet(2, 2)),
                          c = m.set_var(IntSet(1, 2), IntSet(1, 2));
             return [a, b, c](Gecode::Model& m) { rel(m, a, SOT_UNION, b, SRT_EQ, c); };
         },
         false},
        {"SetWeights",
         [](Gecode::Model& m) -> Post {
             const SetRef a = m.set_var(IntSet(1, 3), IntSet(1, 3));
             const IntRef sum = m.int_var(60, 60);
             return [a, sum](Gecode::Model& m) { weights(m, IntArgs({1, 2, 3}), IntArgs({10, 20, 30}), a, sum); };
         },
         false},
        {"SetCount",
         [](Gecode::Model& m) -> Post {
             const SetRef a = m.set_var(1, 2), b = m.set_var(1, 2);
             const IntRef n = m.int_var(0, 2);
             return [a, b, n](Gecode::Model& m) { count(m, {a, b}, a, IRT_EQ, n); };
         },
         false},
        {"SetMember",
         [](Gecode::Model& m) -> Post {
             const SetRef a = m.set_var(1, 2), b = m.set_var(1, 2);
             return [a, b](Gecode::Model& m) { member(m, {a, b}, a); };
         },
         false},
        {"SetElement",
         [](Gecode::Model& m) -> Post {
             const SetRef a = m.set_var(IntSet(1, 1), IntSet(1, 1)), b = m.set_var(IntSet(2, 2), IntSet(2, 2)),
                          u = m.set_var(IntSet(1, 2), IntSet(1, 2)), i = m.set_var(IntSet(0, 1), IntSet(0, 1));
             return [a, b, u, i](Gecode::Model& m) { element(m, SOT_UNION, {a, b}, i, u, IntSet(1, 2)); };
         },
         false},
        {"SetIntChannel",
         [](Gecode::Model& m) -> Post {
             const IntRef x = m.int_var(1, 2);
             const auto y = m.set_vars(2, IntSet::empty, IntSet(0, 0));
             return [x, y](Gecode::Model& m) { gecode_int_set_channel(m, {x}, 0, {y[0], y[1]}, 1); };
         },
         false},
        {"SetBranch",
         [](Gecode::Model& m) -> Post {
             const auto x = m.set_vars(2, IntSet::empty, IntSet(1, 2));
             return [x](Gecode::Model& m) { branch(m, x, SET_VAR_NONE(), SET_VAL_MIN_INC()); };
         },
         false},
        {"SetBranchSymmetries",
         [](Gecode::Model& m) -> Post {
             const auto x = m.set_vars(2, IntSet::empty, IntSet(1, 2));
             branch(m, x, SET_VAR_NONE(), SET_VAL_MIN_INC(), {variable_symmetry(x)});
             return [x](Gecode::Model& m) {
                 branch(m, x, SET_VAR_NONE(), SET_VAL_MIN_INC(), {value_symmetry(IntArgs({1, 2}))});
             };
         },
         true},
    };
#endif

    /// One registered construction rollback test for each posting.
    class ConstructionRollbacks {
        std::vector<std::unique_ptr<ConstructionRollback>> tests;

        void
        add(std::span<const Posting> postings) {
            for (const Posting& posting : postings)
                tests.emplace_back(new ConstructionRollback(posting));
        }

    public:
        ConstructionRollbacks() {
            add(variable_postings);
            add(int_postings);
            add(bool_postings);
            add(global_postings);
            add(extensional_postings);
            add(scheduling_postings);
            add(custom_postings);
            add(search_postings);
            add(open_list_postings);
#ifdef GECODE_HAS_FLOAT_VARS
            add(float_postings);
#endif
#ifdef GECODE_HAS_SET_VARS
            add(set_postings);
#endif
        }
    } construction_rollbacks;

    /// The check that a compiled artifact is the expected result.
    using Check = std::function<bool(CompiledModel&)>;

    /// Whether the root of \a artifact has not failed.
    static bool
    solvable(CompiledModel& artifact) {
        return artifact.root()->status() != SS_FAILED;
    }

    /// Direct compilation with only the optional pass \a pass added.
    static ModelCompileOptions
    with_pass(const char* pass) {
        ModelCompileOptions options(ModelCompileLevel::Direct);
        options.enable_passes = {pass};
        return options;
    }

    /// The printed form of \a model.
    static std::string
    printed(const Gecode::Model& model) {
        std::ostringstream out;
        print(out, model);
        return out.str();
    }

    /// The printed form of \a compiled.
    static std::string
    printed(const CompiledModel& compiled) {
        std::ostringstream out;
        print(out, compiled);
        return out.str();
    }

    /**
     * One compilation exercised by CompilationRollback: \a prepare builds a
     * model and returns the check of its compilation with \a options.
     */
    struct Compilation {
        const char* name;
        Check (*prepare)(Gecode::Model&);
        ModelCompileOptions options;
    };

    /**
     * Whether a compilation fails without effect at every injected
     * failure, first at compilation fault points and then at heap
     * allocations: the model keeps its footprint and printed form and
     * still compiles to an artifact that passes the check, and the
     * compilation finally passes its check.
     */
    class CompilationRollback : public Test::Base {
        const Compilation& compilation;

        bool
        rolls_back(Phase phase) const {
            unsigned long long failures = 0;
            for (unsigned long long failure = 0; failure < failure_limit; ++failure) {
                Gecode::Model model;
                const Check expected = compilation.prepare(model);
                const Footprint before(model);
                const std::string source = printed(model);
                Support::FailPoint::fail_after(phase, failure);
                try {
                    CompiledModel artifact = model.compile(compilation.options);
                    Support::FailPoint::reset();
                    // Every compilation allocates from the heap.
                    return (failures > 0 || phase != Phase::Heap) && expected(artifact);
                } catch (const MemoryExhausted&) {
                    Support::FailPoint::reset();
                    ++failures;
                    CompiledModel recompiled = model.compile(compilation.options);
                    if (Footprint(model) != before || printed(model) != source || !expected(recompiled))
                        return false;
                }
            }
            return false;
        }

    public:
        explicit CompilationRollback(const Compilation& compilation0)
            : Test::Base(std::string("Fault::Model::Compilation::") + compilation0.name), compilation(compilation0) {}
        bool
        run() override {
            Scope scope;
            return rolls_back(Phase::ModelCompilation) && rolls_back(Phase::Heap);
        }
    };

    /// Scheduling and packing.
    const Compilation scheduling_compilations[] = {
        {"UnaryCommonOperations",
         [](Gecode::Model& m) -> Check {
             const auto starts = m.int_vars(2, 0, 2);
             unary(m, {starts[0], starts[1]}, IntArgs({1, 1}));
             unary(m, {starts[0], starts[1]}, IntArgs({1, 1}));
             return
                 [](CompiledModel& artifact) { return artifact.report().common_operations == 1 && solvable(artifact); };
         },
         ModelCompileLevel::Advanced},
        {"Rectangles",
         [](Gecode::Model& m) -> Check {
             const auto x = m.int_vars(2, 0, 2), y = m.int_vars(2, 0, 1);
             diffn_nonstrict(m, {x[0], x[1]}, IntArgs({0, 2}), {y[0], y[1]}, IntArgs({1, 1}));
             return solvable;
         },
         ModelCompileLevel::Direct},
        {"Cumulatives",
         [](Gecode::Model& m) -> Check {
             const auto s = m.int_vars(2, 0, 4), d = m.int_vars(2, 1, 2), u = m.int_vars(2, 1, 2),
                        machine = m.int_vars(2, 0, 1);
             const auto q = m.bool_vars(2);
             cumulatives(m, {machine[0], machine[1]}, {s[0], s[1]}, {d[0], d[1]}, {u[0], u[1]}, IntArgs({3, 4}), true,
                         {q[0], q[1]});
             return solvable;
         },
         ModelCompileLevel::Direct},
        {"FlexibleUnary",
         [](Gecode::Model& m) -> Check {
             const auto s = m.int_vars(2, 0, 2), d = m.int_vars(2, 0, 2);
             const auto q = m.bool_vars(2);
             gecode_schedule_unary(m, {s[0], s[1]}, {d[0], d[1]});
             gecode_schedule_unary(m, {s[0], s[1]}, {d[0], d[1]}, {q[0], q[1]});
             return solvable;
         },
         ModelCompileLevel::Direct},
        {"CompactCumulative",
         [](Gecode::Model& m) -> Check {
             const auto s = m.int_vars(2, 0, 3), d = m.int_vars(2, 0, 2), u = m.int_vars(2, 1, 2);
             const IntRef c = m.int_var(1, 3);
             cumulative(m, c, {s[0], s[1]}, {d[0], d[1]}, {u[0], u[1]});
             return solvable;
         },
         ModelCompileLevel::Direct},
        {"ExplicitEndScheduling",
         [](Gecode::Model& m) -> Check {
             const auto s = m.int_vars(2, 0, 4), d = m.int_vars(2, 1, 2), e = m.int_vars(2, 1, 6),
                        u = m.int_vars(2, 1, 2), machine = m.int_vars(2, 0, 1);
             const IntRef c = m.int_var(1, 3);
             unary(m, {s[0], s[1]}, {d[0], d[1]}, {e[0], e[1]});
             cumulative(m, c, {s[0], s[1]}, {d[0], d[1]}, {e[0], e[1]}, IntArgs({1, 2}));
             cumulatives(m, {machine[0], machine[1]}, {s[0], s[1]}, {d[0], d[1]}, {e[0], e[1]}, {u[0], u[1]},
                         IntArgs({3, 4}), true);
             return solvable;
         },
         ModelCompileLevel::Full},
        {"ExplicitEndRectangles",
         [](Gecode::Model& m) -> Check {
             const auto x = m.int_vars(2, 0, 2), w = m.int_vars(2, 0, 2), xe = m.int_vars(2, 0, 4),
                        y = m.int_vars(2, 0, 1), h = m.int_vars(2, 1, 1), ye = m.int_vars(2, 1, 2);
             const auto q = m.bool_vars(2);
             no_overlap(m, {x[0], x[1]}, {w[0], w[1]}, {xe[0], xe[1]}, {y[0], y[1]}, {h[0], h[1]}, {ye[0], ye[1]},
                        {q[0], q[1]});
             return solvable;
         },
         ModelCompileLevel::Full},
        {"Alternative",
         [](Gecode::Model& m) -> Check {
             const IntRef start = m.int_var(0, 5), duration = m.int_var(0, 5);
             const auto starts = m.int_vars(2, 0, 5), durations = m.int_vars(2, 1, 2);
             const BoolRef present = m.bool_var();
             const auto presents = m.bool_vars(2);
             alternative(m, {start, present}, duration, {{starts[0], presents[0]}, {starts[1], presents[1]}},
                         {durations[0], durations[1]});
             return solvable;
         },
         ModelCompileLevel::Direct},
        {"OptionalBinPacking",
         [](Gecode::Model& m) -> Check {
             const IntRef load = m.int_var(2, 2), bin = m.int_var(0, 0);
             const BoolRef present = m.bool_var(1, 1);
             bin_packing(m, {load}, {bin}, IntArgs({2}), {present});
             return solvable;
         },
         ModelCompileLevel::Direct},
        {"Knapsack",
         [](Gecode::Model& m) -> Check {
             const auto k = m.int_vars(2, 0, 2);
             const IntRef weight = m.int_var(0, 20), profit = m.int_var(0, 20);
             knapsack(m, IntArgs({3, 5}), IntArgs({4, 7}), {k[0], k[1]}, weight, profit);
             return solvable;
         },
         ModelCompileLevel::Direct},
    };

    /// Legalization of integer, graph and expression records.
    const Compilation legalization_compilations[] = {
        {"CountMatchesLegalization",
         [](Gecode::Model& m) -> Check {
             const IntRef x = m.int_var(-10, Int::Limits::max), n = m.int_var(0, 2);
             count(m, {x, x}, IntArgs({Int::Limits::min, -9}), IRT_EQ, n);
             return solvable;
         },
         ModelCompileLevel::Direct},
        {"OptionalDistinct",
         [](Gecode::Model& m) -> Check {
             const auto x = m.int_vars(2, 0, 2);
             const auto p = m.bool_vars(3);
             distinct(m, {{x[0], p[0]}, {x[0], p[1]}, {x[1], p[2]}});
             return solvable;
         },
         ModelCompileLevel::Direct},
        {"ArrayUpdate",
         [](Gecode::Model& m) -> Check {
             const IntRef a = m.int_var(1, 1), p = m.int_var(1, 1), v = m.int_var(2, 2), o = m.int_var(2, 2);
             write(m, 1, {a}, p, v, {o});
             return solvable;
         },
         ModelCompileLevel::Direct},
        // The const compile shares the automata, so regular-to-dfa copies them.
        {"RegularToDfa",
         [](Gecode::Model& m) -> Check {
             const auto x = m.int_vars(2, 1, 2);
             const IntRef cost = m.int_var(0, 20);
             regular(m, {x[0], x[1]}, 2, 2, IntArgs({1, 2, 2, 1}), 1, IntSet({1, 2}));
             regular_nfa(m, {x[0], x[1]}, 2, 2, {IntSet({1, 2}), IntSet({1}), IntSet({2}), IntSet({1})}, 1,
                         IntSet({1, 2}));
             cost_regular(m, {x[0], x[1]}, 2, 2, IntArgs({1, 2, 2, 1}), 1, IntSet({1, 2}), IntArgs({1, 3, 2, 4}), cost);
             branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
             return solvable;
         },
         ModelCompileLevel::Direct},
        // Graph legalization decomposes trees, paths and Steiner trees first.
        {"GraphTrees",
         [](Gecode::Model& m) -> Check {
             const auto n = m.bool_vars(6), e = m.bool_vars(4);
             const IntRef root = m.int_var(0, 1), x = m.int_var(0, 9), c = m.int_var(0, 9), s = m.int_var(0, 9);
             dtree(m, IntArgs({0}), IntArgs({1}), root, {n[0], n[1]}, {e[0]});
             rel(m, x, IRT_LQ, c);
             weighted_spanning_tree(m, 2, IntArgs({0}), IntArgs({1}), IntArgs({3}), {e[1]}, c);
             graph_path(m, IntArgs({0}), IntArgs({1}), 0, 1, {n[2], n[3]}, {e[2]});
             steiner(m, IntArgs({0}), IntArgs({1}), IntArgs({2}), {n[4], n[5]}, {e[3]}, s);
             return solvable;
         },
         ModelCompileLevel::Direct},
        // Reachability decomposes after the trees, around other operations.
        {"GraphReachability",
         [](Gecode::Model& m) -> Check {
             const auto n = m.bool_vars(6), e = m.bool_vars(3);
             const IntRef root = m.int_var(0, 1), x = m.int_var(0, 3);
             dreachable(m, IntArgs({0}), IntArgs({1}), root, {n[0], n[1]}, {e[0]});
             rel(m, x, IRT_LQ, root);
             tree(m, IntArgs({0}), IntArgs({1}), 0, {n[2], n[3]}, {e[1]});
             reachable(m, IntArgs({0}), IntArgs({1}), 0, {n[4], n[5]}, {e[2]});
             return solvable;
         },
         ModelCompileLevel::Direct},
        // Expression legalization lowers each record, then the pending objective.
        {"Expressions",
         [](Gecode::Model& m) -> Check {
             const auto x = m.int_vars(3, 0, 3);
             const BoolRef b = m.bool_var(), c = m.bool_var();
             rel(m, ite(Gecode::Model::BoolExpr(b), x[0] + 1, x[1] * 2) == x[2]);
             rel(m, x[0], IRT_LQ, x[1]);
             rel(m, (x[0] * x[1] >= 2) || Gecode::Model::BoolExpr(c), eqv(b));
             (void)expr(m, abs(x[2] - x[0]));
             minimize(m, std::vector<Gecode::Model::IntExpr>{x[0] * x[2], x[1]});
             return solvable;
         },
         ModelCompileLevel::Direct},
    };

    /// Optional passes and the fused Basic rebuild.
    const Compilation pass_compilations[] = {
        {"AutoTable",
         [](Gecode::Model& m) -> Check {
             const auto x = m.int_vars(2, 0, 1);
             const auto z = m.int_aux(0, 2);
             linear(m, IntArgs({1, 1, -1}), std::vector<Gecode::Model::IntExpr>{x[0], x[1], z}, IRT_EQ, 0);
             rel(m, z == 1);
             branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
             return [](CompiledModel& artifact) {
                 return diagnostics(artifact).auto_tables == 1 && ModelSupport::solution_count(artifact) == 2;
             };
         },
         with_pass("auto-table")},
        {"DistinctClique",
         [](Gecode::Model& m) -> Check {
             const auto x = m.int_vars(4, 0, 3);
             for (std::size_t i = 0; i < x.size(); i++)
                 for (std::size_t j = i + 1; j < x.size(); j++)
                     rel(m, x[i] != x[j]);
             branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
             return [](CompiledModel& artifact) {
                 return diagnostics(artifact).distinct_cliques == 1 &&
                        diagnostics(artifact).replaced_disequalities == 6 &&
                        ModelSupport::solution_count(artifact) == 24;
             };
         },
         with_pass("distinct-clique")},
        {"LiftedCumulative",
         [](Gecode::Model& m) -> Check {
             const auto s = m.int_vars(4, 0, 4);
             std::vector<IntRef> d;
             d.reserve(4);
             for (int i = 0; i < 4; i++)
                 d.push_back(m.int_var(2, 2));
             const int demands[3][4] = {{3, 1, 2, 4}, {1, 3, 2, 4}, {2, 2, 1, 4}};
             for (const auto& row : demands) {
                 std::vector<IntRef> u;
                 for (int demand : row)
                     u.push_back(m.int_var(demand, demand));
                 cumulative(m, m.int_var(5, 5), {s[0], s[1], s[2], s[3]}, d, u, IPL_DOM);
             }
             branch(m, s, INT_VAR_NONE(), INT_VAL_MIN());
             return [](CompiledModel& artifact) {
                 return diagnostics(artifact).lifted_cumulative_constraints > 0 && solvable(artifact);
             };
         },
         with_pass("lifted-cumulative")},
        // Aliasing, liveness and CSE fuse into one Basic rebuild at O2.
        // Aliasing skips variables that a linear also uses.
        {"FusedBasic",
         [](Gecode::Model& m) -> Check {
             const auto x = m.int_vars(2, 0, 2), y = m.int_vars(2, 0, 2);
             const BoolRef b = m.bool_var();
             (void)m.int_aux(0, 5);
             rel(m, x[0] == x[1]);
             rel(m, y[0] + y[1] <= 3);
             rel(m, y[0] + y[1] <= 3);
             rel(m, b + y[1] <= 2);
             output(m, x[0]);
             branch(m, {x[0]}, INT_VAR_NONE(), INT_VAL_MIN());
             branch(m, y, INT_VAR_NONE(), INT_VAL_MIN());
             branch(m, {b}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
             return [](CompiledModel& artifact) {
                 const ModelCompileReport& report = artifact.report();
                 return report.aliases == 1 && report.dead_variables == 1 && report.common_operations == 1 &&
                        ModelSupport::solution_count(artifact) == 42;
             };
         },
         ModelCompileLevel::Advanced},
    };

#ifdef GECODE_HAS_FLOAT_VARS
    /// Float records.
    const Compilation float_compilations[] = {
        {"FloatCore",
         [](Gecode::Model& m) -> Check {
             const BoolRef control = m.bool_var();
             // Compilation collects the unused Aux but keeps the unused Ref.
             const FloatRef unused = m.float_var(-1.0, 1.0);
             (void)m.float_aux(-1.0, 1.0);
             const auto x = m.float_vars(2, 0.0, 2.0);
             rel(m, x[0], FRT_EQ, x[1], eqv(control));
             rel(m, x[0], FRT_EQ, x[1], eqv(control));
             mult(m, x[0], x[1], x[1]);
             mult(m, x[0], x[1], x[1]);
             output(m, x[0]);
             minimize(m, x[1]);
             return [unused](CompiledModel& artifact) {
                 auto root = artifact.root();
                 return artifact.float_var_count() == 3 && artifact.report().dead_variables == 1 &&
                        artifact.report().common_operations == 2 && root->status() != SS_FAILED &&
                        root->var(unused).min() == -1.0 && root->var(unused).max() == 1.0;
             };
         },
         ModelCompileLevel::Advanced},
        {"FloatIte",
         [](Gecode::Model& m) -> Check {
             const BoolRef yes = m.bool_var(1, 1);
             const FloatRef y = m.float_var(2.0, 2.0);
             FloatValArgs branches(2);
             branches[0] = 2;
             branches[1] = 7;
             ite(m, {yes, yes}, branches, y);
             return solvable;
         },
         ModelCompileLevel::Direct},
        {"FloatNeural",
         [](Gecode::Model& m) -> Check {
             const FloatRef x = m.float_var(1, 1), y = m.float_var(1, 1);
             IntArgs input_id(1), output_id(1), parents(1), first(2);
             FloatValArgs bias(2), weights(1);
             input_id[0] = 0;
             output_id[0] = 1;
             parents[0] = 0;
             first[0] = 0;
             first[1] = 0;
             bias[0] = 0;
             bias[1] = 0;
             weights[0] = 1;
             neural_net(m, {x}, input_id, {y}, output_id, bias, weights, parents, first, ModelNeuronType::Relu);
             return solvable;
         },
         ModelCompileLevel::Direct},
        {"FloatPiecewise",
         [](Gecode::Model& m) -> Check {
             const FloatRef x = m.float_var(1, 1), y = m.float_var(2, 2);
             FloatValArgs x0(1), x1(1), y0(1), y1(1);
             x0[0] = 0;
             x1[0] = 2;
             y0[0] = 1;
             y1[0] = 3;
             piecewise_linear(m, x, y, FloatValArgs({0, 1, 3}), FloatValArgs({0, 2, 1}));
             piecewise_linear_non_continuous(m, x, y, x0, x1, y0, y1);
             return solvable;
         },
         ModelCompileLevel::Direct},
        {"FloatExpressions",
         [](Gecode::Model& m) -> Check {
             const auto x = m.float_vars(2, 0.0, 2.0);
             const BoolRef c = m.bool_var();
             (void)expr(m, x[0] * x[1] + FloatVal(0.5));
             rel(m, x[0], FRT_LQ, x[1]);
             rel(m, sqr(x[0]) <= x[1] + FloatVal(1), eqv(c));
             return solvable;
         },
         ModelCompileLevel::Direct},
    };
#endif

#ifdef GECODE_HAS_SET_VARS
    /// Set records.
    const Compilation set_compilations[] = {
        {"SetGlobalCardinality",
         [](Gecode::Model& m) -> Check {
             const SetRef a = m.set_var(1, 2), b = m.set_var(1, 2);
             const IntRef n = m.int_var(0, 2);
             global_cardinality(m, {a, b}, IntArgs({1, 2}), std::vector<IntRef>{n, n}, true);
             return solvable;
         },
         ModelCompileLevel::Direct},
        {"SetMember",
         [](Gecode::Model& m) -> Check {
             const SetRef a = m.set_var(1, 2), b = m.set_var(1, 2);
             member(m, {a, b}, a);
             return solvable;
         },
         ModelCompileLevel::Basic},
        {"SetGlobals",
         [](Gecode::Model& m) -> Check {
             const SetRef a = m.set_var(IntSet::empty, IntSet(1, 2)), b = m.set_var(IntSet::empty, IntSet(1, 2));
             const IntRef i = m.int_var(0, 1), t = m.int_var(0, 3);
             distinct(m, {a, b});
             count(m, {a, b}, IntSet(1, 1), IRT_LQ, 1, eqv(true));
             sum_pred(m, i, {IntSet(0, 0), IntSet({0, 1})}, IntArgs({1, 2}), t);
             return solvable;
         },
         ModelCompileLevel::Direct},
        {"SetExpressions",
         [](Gecode::Model& m) -> Check {
             using SetExpr = Gecode::Model::SetExpr;
             const SetRef a = m.set_var(IntSet::empty, IntSet(1, 2)), b = m.set_var(IntSet::empty, IntSet(1, 2)),
                          c = m.set_var(IntSet::empty, IntSet(1, 2));
             const BoolRef q = m.bool_var();
             rel(m, SetExpr(a) == (SetExpr(b) | SetExpr(c)));
             rel(m, (SetExpr(a) & SetExpr(b)) != SetExpr(c), eqv(q));
             (void)expr(m, SetExpr(b) - SetExpr(c));
             return solvable;
         },
         ModelCompileLevel::Direct},
    };
#endif

    /// One registered compilation rollback test for each compilation.
    class CompilationRollbacks {
        std::vector<std::unique_ptr<CompilationRollback>> tests;

        void
        add(std::span<const Compilation> compilations) {
            for (const Compilation& compilation : compilations)
                tests.emplace_back(new CompilationRollback(compilation));
        }

    public:
        CompilationRollbacks() {
            add(scheduling_compilations);
            add(legalization_compilations);
            add(pass_compilations);
#ifdef GECODE_HAS_FLOAT_VARS
            add(float_compilations);
#endif
#ifdef GECODE_HAS_SET_VARS
            add(set_compilations);
#endif
        }
    } compilation_rollbacks;

    /**
     * Whether exact graph legalization lets memory exhaustion propagate.
     * The decompositions post into a generated model and so pass model
     * construction fault points. Every injected failure must reach the
     * caller as MemoryExhausted, and the compilation must finally succeed.
     */
    class GraphLegalizationExhaustion : public Test::Base {
        /// Post a directed tree and a directed reachability over two nodes.
        static void
        post_graphs(Gecode::Model& m) {
            const auto nodes = m.bool_vars(2), edges = m.bool_vars(1);
            const IntRef tree_root = m.int_var(0, 1), reach_root = m.int_var(0, 1);
            dtree(m, IntArgs({0}), IntArgs({1}), tree_root, {nodes[0], nodes[1]}, {edges[0]});
            dreachable(m, IntArgs({0}), IntArgs({1}), reach_root, {nodes[0], nodes[1]}, {edges[0]});
        }

    public:
        GraphLegalizationExhaustion() : Test::Base("Fault::Model::GraphLegalizationExhaustion") {}
        bool
        run() override {
            Scope scope;
            unsigned long long failures = 0;
            for (unsigned long long failure = 0; failure < failure_limit; ++failure) {
                Gecode::Model model;
                post_graphs(model);
                Support::FailPoint::fail_after(Phase::ModelConstruction, failure);
                try {
                    CompiledModel artifact = model.compile(ModelCompileLevel::Direct);
                    Support::FailPoint::reset();
                    return failures > 0 && solvable(artifact);
                } catch (const MemoryExhausted&) {
                    Support::FailPoint::reset();
                    ++failures;
                }
            }
            return false;
        }
    } graph_legalization_exhaustion;

    /**
     * Whether a compilation that dumps around a fused Basic pass fails
     * without effect at every injected failure, and finally writes both
     * dumps. Settling at the dump point adds a Basic run that allocates.
     */
    class PassDumpRollback : public Test::Base {
    public:
        PassDumpRollback() : Test::Base("Fault::Model::PassDumpRollback") {}
        bool
        run() override {
            Scope scope;
            for (unsigned long long failure = 0; failure < failure_limit; ++failure) {
                Gecode::Model model;
                const auto x = model.int_vars(3, 0, 3);
                rel(model, x[0] == x[1]);
                rel(model, x[0] * x[2] <= 4);
                branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
                const Footprint before(model);
                std::ostringstream out;
                ModelCompileOptions options;
                options.level = ModelCompileLevel::Basic;
                model_dump_pass(options, "aliasing", out);
                Support::FailPoint::fail_after(Phase::ModelCompilation, failure);
                try {
                    CompiledModel artifact = model.compile(options);
                    Support::FailPoint::reset();
                    const std::string text = out.str();
                    return text.starts_with("model before pass aliasing: ") &&
                           text.contains("model after pass aliasing: ") && solvable(artifact);
                } catch (const MemoryExhausted&) {
                    Support::FailPoint::reset();
                    CompiledModel unchanged = model.compile(ModelCompileLevel::Direct);
                    if (Footprint(model) != before || !solvable(unchanged))
                        return false;
                }
            }
            return false;
        }
    } pass_dump_rollback;

    class IntegerArithmeticLegalizationRollback : public Test::Base {
    public:
        IntegerArithmeticLegalizationRollback() : Test::Base("Fault::Model::IntegerArithmeticLegalizationRollback") {}
        bool
        run() override {
            Scope scope;
            bool succeeded = false;
            for (unsigned long long failure = 0; !succeeded; failure++) {
                Gecode::Model model;
                auto x = model.int_vars(3, -4, 4);
                flatzinc_int_arithmetic(model, ModelIntArithmeticOpcode::IntPlus, x[0], 2, x[2]);
                flatzinc_int_arithmetic(model, ModelIntArithmeticOpcode::IntNegate, x[1], -2);
                mult(model, x[0], x[1], x[2]);
                const std::uint64_t revision = Inspector::revision(model);
                Support::FailPoint::fail_after(Phase::ModelCompilation, failure);
                try {
                    CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
                    succeeded = true;
                    if (compiled.operation_count() != 3 || Compiled::IntArithmetic::records(compiled).size() != 1)
                        return false;
                } catch (const MemoryExhausted&) {
                    Support::FailPoint::reset();
                    if (Inspector::revision(model) != revision || model.operation_count() != 3)
                        return false;
                    CompiledModel intact = model.compile(ModelCompileLevel::Direct);
                    if (intact.operation_count() != 3 || Compiled::IntArithmetic::records(intact).size() != 1)
                        return false;
                }
                Support::FailPoint::reset();
            }
            return succeeded;
        }
    } integer_arithmetic_legalization_rollback;

    class IntGlobalLegalizationRollback : public Test::Base {
    public:
        IntGlobalLegalizationRollback() : Test::Base("Fault::Model::IntGlobalLegalizationRollback") {}
        bool
        run() override {
            Scope scope;
            bool succeeded = false;
            for (unsigned long long failure = 0; !succeeded; failure++) {
                Gecode::Model model;
                auto x = model.int_vars(4, 0, 3);
                distinct(model, {x[0], x[1], x[2], x[3]}, IntSet({0, 2, 3}));
                const std::uint64_t revision = Inspector::revision(model);
                Support::FailPoint::fail_after(Phase::ModelCompilation, failure);
                try {
                    CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
                    succeeded = true;
                    if (compiled.operation_count() != 16 || Compiled::Table::records(compiled).size() != 4)
                        return false;
                } catch (const MemoryExhausted&) {
                    Support::FailPoint::reset();
                    if (Inspector::revision(model) != revision || model.operation_count() != 1)
                        return false;
                    CompiledModel intact = model.compile(ModelCompileLevel::Direct);
                    if (intact.operation_count() != 16 || Compiled::Table::records(intact).size() != 4)
                        return false;
                }
                Support::FailPoint::reset();
            }
            return succeeded;
        }
    } int_global_legalization_rollback;

    class CountGlobalLegalizationRollback : public Test::Base {
    public:
        CountGlobalLegalizationRollback() : Test::Base("Fault::Model::CountGlobalLegalizationRollback") {}
        bool
        run() override {
            Scope scope;
            for (int shape = 0; shape < 3; shape++) {
                bool succeeded = false;
                for (unsigned long long failure = 0; !succeeded; failure++) {
                    Gecode::Model model;
                    auto x = model.int_vars(3, shape == 2 ? -1000 : 0, shape == 2 ? 1000 : 2);
                    if (shape == 0) {
                        IntRef count = model.int_var(0, 3);
                        gecode_global_cardinality(model, {x[0], x[1], x[2]}, IntArgs({1}), {count});
                    } else {
                        gecode_global_cardinality(model, {x[0], x[1], x[2]}, IntArgs({1}), IntArgs({0}), IntArgs({3}));
                    }
                    const std::uint64_t revision = Inspector::revision(model);
                    Support::FailPoint::fail_after(Phase::ModelCompilation, failure);
                    try {
                        CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
                        succeeded = true;
                        if (compiled.root()->status() == SS_FAILED)
                            return false;
                    } catch (const MemoryExhausted&) {
                        Support::FailPoint::reset();
                        if (Inspector::revision(model) != revision || model.operation_count() != 1)
                            return false;
                        if (model.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                            return false;
                    }
                    Support::FailPoint::reset();
                }
                if (!succeeded)
                    return false;
            }
            return true;
        }
    } count_global_legalization_rollback;

    /**
     * Whether destroying a Boolean chain deeper than the nested release
     * limit frees every node when deferring a release runs out of memory.
     */
    class DeepExpressionRelease : public Test::Base {
        /// Deep enough to defer, shallow enough to recurse on a test thread.
        static constexpr int links = 500;

    public:
        DeepExpressionRelease() : Test::Base("Fault::Model::DeepExpressionRelease") {}
        bool
        run() override {
            Scope scope;
            for (unsigned long long failure = 0; failure < 4; ++failure) {
                Gecode::Model model;
                const BoolRef x = model.bool_var(0, 1), y = model.bool_var(0, 1);
                Model::BoolExpr chain = Model::BoolExpr(x) && Model::BoolExpr(y);
                // Internal: freeing the nodes is a memory property that no public view shows.
                const std::weak_ptr<const ModelDetail::BoolExpressionNode> bottom = ModelDetail::Access::node(chain);
                for (int i = 0; i < links; ++i)
                    chain = std::move(chain) && Model::BoolExpr(i % 2 == 0 ? x : y);
                const std::weak_ptr<const ModelDetail::BoolExpressionNode> top = ModelDetail::Access::node(chain);
                Support::FailPoint::fail_after(Phase::Heap, failure);
                chain = Model::BoolExpr();
                Support::FailPoint::reset();
                if (!bottom.expired() || !top.expired())
                    return false;
            }
            return true;
        }
    } deep_expression_release;

    /**
     * Whether failing root() at every heap allocation leaves the artifact
     * intact: each failure reaches the caller as MemoryExhausted, and the
     * same artifact then roots and finds the solutions it had before.
     */
    class RootRollback : public Test::Base {
        /// Post operations that lower through many families.
        static void
        post_operations(Gecode::Model& m) {
            const auto x = m.int_vars(4, 0, 3);
            const auto b = m.bool_vars(2);
            const auto c = m.int_vars(3, 0, 1);
            const auto s = m.int_vars(2, 0, 3);
            const IntRef product = m.int_var(0, 9), matches = m.int_var(0, 4), picked = m.int_var(0, 3);
            distinct(m, {x[0], x[1], x[2]});
            rel(m, x[0] + x[1] + x[2] <= 5);
            rel(m, x[0] < x[1], eqv(b[0]));
            mult(m, x[0], x[1], product);
            count(m, {x[0], x[1], x[2], x[3]}, IntArgs({0, 1, 0, 1}), IRT_EQ, matches);
            rel(m, {x[0], x[3]}, IRT_LQ);
            element(m, IntArgs({3, 2, 1, 0}), x[3], picked);
            TupleSet tuples(2);
            tuples.add(IntArgs({0, 1})).add(IntArgs({1, 2})).add(IntArgs({0, 3})).finalize();
            extensional(m, {x[0], x[3]}, tuples);
            extensional(m, c, binary_dfa());
            clause(m, BOT_OR, {b[0]}, {b[1]}, 1);
            linear(m, IntArgs({1, 1}), {b[0], b[1]}, IRT_LQ, 1);
            cumulative(m, m.int_var(2, 2), {s[0], s[1]}, {m.int_var(2, 2), m.int_var(2, 2)},
                       {m.int_var(1, 1), m.int_var(2, 2)});
            unary(m, {s[0], s[1]}, IntArgs({1, 1}));
#ifdef GECODE_HAS_FLOAT_VARS
            const FloatRef f = m.float_var(0.0, 3.0), g = m.float_var(0.0, 9.0);
            channel(m, x[3], f);
            mult(m, f, f, g);
#endif
#ifdef GECODE_HAS_SET_VARS
            const SetRef a = m.set_var(IntSet::empty, IntSet(1, 2));
            weights(m, IntArgs({1, 2}), IntArgs({1, 2}), a, x[3]);
            branch(m, {a}, SET_VAR_NONE(), SET_VAL_MIN_INC());
#endif
            branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
            branch(m, c, INT_VAR_NONE(), INT_VAL_MIN());
            branch(m, s, INT_VAR_NONE(), INT_VAL_MIN());
            branch(m, b, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            const OpenIntRefList tiles = m.open_int_list(IntSet(0, 1), 2);
            const OpenIntRefList path = m.open_int_list(
                IntSet(0, 1), [tiles](Space& home, OpenIntVarList y, int i) { copy_position(home, tiles, y, i); }, 2);
            rel(m, path.length() >= 1);
            distinct(m, path);
            branch(m, path, INT_VAR_NONE(), INT_VAL_MIN());
            branch(m, tiles, INT_VAR_NONE(), INT_VAL_MIN());
            output(m, x);
            output(m, path);
            minimize(m, x[3]);
        }

    public:
        RootRollback() : Test::Base("Fault::Model::RootRollback") {}
        bool
        run() override {
            Scope scope;
            Gecode::Model model;
            post_operations(model);
            const CompiledModel artifact = model.compile(ModelCompileLevel::Direct);
            const unsigned int solutions = ModelSupport::solution_count(artifact);
            if (solutions == 0)
                return false;
            unsigned long long failures = 0;
            for (unsigned long long failure = 0; failure < failure_limit; ++failure) {
                Support::FailPoint::fail_after(Phase::Heap, failure);
                try {
                    const std::unique_ptr<ModelSpace> root = artifact.root();
                    Support::FailPoint::reset();
                    return failures > 0 && root->status() != SS_FAILED &&
                           ModelSupport::solution_count(artifact) == solutions;
                } catch (const MemoryExhausted&) {
                    Support::FailPoint::reset();
                    ++failures;
                    if (ModelSupport::solution_count(artifact) != solutions)
                        return false;
                }
            }
            return false;
        }
    } root_rollback;

} // namespace Test::ModelFault

// STATISTICS: test-model
