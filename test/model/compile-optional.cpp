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

/*
 * Optional pass tests, grouped by pass: each pass is selectable on its
 * own, rewrites its targets, and keeps the solutions.
 */

#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/model/passes.hh>
#include <gecode/minimodel.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::check;
    using ModelSupport::handles;
    using ModelSupport::Inspector;
    using ModelSupport::keeps_solutions;
    using ModelSupport::rejects;
    using ModelSupport::solution_count;
    using ModelSupport::solution_set;

    /// CSE merges two records only when every field agrees, including
    /// whether a field holds a constant or a variable.
    class CseKeyFields : public Test::Base {
    public:
        CseKeyFields() : Test::Base("Model::Compile::Optional::Cse::KeyFields") {}
        bool
        run() override {
            ModelCompileOptions options;
            options.level = ModelCompileLevel::Basic;
            options.enable_passes = {"cse"};
            {
                // The constant result 0 and the variable with local index 0 must
                // not merge: x[index]=0 and x[index]=result leave 27 solutions.
                Gecode::Model model;
                IntRef result = model.int_var(0, 2);
                auto x = model.int_vars(3, 0, 2);
                IntRef index = model.int_var(0, 2);
                element(model, x, index, 0, result);
                element(model, x, index, 0, 0);
                branch(model, {result, x[0], x[1], x[2], index}, INT_VAR_NONE(), INT_VAL_MIN());
                if (!check(solution_count(model.compile(options)) == 27, "element solution count") ||
                    !check(
                        keeps_solutions(model, options, ModelCompileLevel::Direct, {result, x[0], x[1], x[2], index}),
                        "element solutions"))
                    return false;
            }
            {
                // The same holds for a Boolean aggregate result: and(b)=0 and
                // and(b)=result leave 3 solutions.
                Gecode::Model model;
                BoolRef result = model.bool_var();
                auto b = model.bool_vars(2);
                rel(model, BOT_AND, {b[0], b[1]}, result);
                rel(model, BOT_AND, {b[0], b[1]}, 0);
                branch(model, {result, b[0], b[1]}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                if (!check(solution_count(model.compile(options)) == 3, "aggregate solution count") ||
                    !check(keeps_solutions(model, options, ModelCompileLevel::Direct, {}, {result, b[0], b[1]}),
                           "aggregate solutions"))
                    return false;
            }
            // Identical records still merge.
            Gecode::Model model;
            auto x = model.int_vars(3, 0, 2);
            IntRef index = model.int_var(0, 2);
            element(model, x, index, 0, 0);
            element(model, x, index, 0, 0);
            branch(model, {x[0], x[1], x[2], index}, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel compiled = model.compile(options);
            return check(compiled.report().common_operations != 0, "identical element records were not merged") &&
                   check(solution_count(compiled) == 27, "merged element solution count") &&
                   check(keeps_solutions(model, options, ModelCompileLevel::Direct, {x[0], x[1], x[2], index}),
                         "merged element solutions");
        }
    } cse_key_fields;

    class ImplicationChains : public Test::Base {

        static void
        right_implication(Gecode::Model& model, const Gecode::Model::BoolExpr& antecedent,
                          const Gecode::Model::BoolExpr& consequent, IntPropLevel ipl = IPL_DEF) {
            rel(model, antecedent, BOT_IMP, consequent, 1, ipl);
        }
        static void
        left_implication(Gecode::Model& model, Gecode::Model::BoolExpr antecedent, Gecode::Model::BoolExpr consequent,
                         IntPropLevel ipl = IPL_DEF) {
            flatzinc_bool_connective(model, std::move(consequent), FlatZincBoolConnective::LeftImp,
                                     std::move(antecedent), FlatZincBool::constant(true), ipl);
        }
        static ModelCompileOptions
        enabled(ModelCompileLevel level = ModelCompileLevel::Direct) {
            ModelCompileOptions options;
            options.level = level;
            options.enable_passes = {"implication-chain"};
            return options;
        }
        static ModelCompileOptions
        disabled(ModelCompileLevel level = ModelCompileLevel::Direct) {
            ModelCompileOptions options;
            options.level = level;
            options.disable_passes = {"implication-chain"};
            return options;
        }
        static Gecode::Model
        chain(unsigned int length = 3) {
            Gecode::Model model;
            BoolRef first = model.bool_var();
            auto intermediates = model.bool_auxs(length - 1);
            BoolRef last = model.bool_var();
            std::vector<Gecode::Model::BoolExpr> variables;
            variables.emplace_back(first);
            for (BoolAux variable : intermediates)
                variables.emplace_back(variable);
            variables.emplace_back(last);
            for (unsigned int i = 0; i < length; i++)
                right_implication(model, variables[i], variables[i + 1], IPL_DOM);
            output(model, first);
            output(model, last);
            return model;
        }
        static ModelCompileOptions
        preset(ModelCompileLevel level) {
            ModelCompileOptions options;
            options.level = level;
            return options;
        }
        /// An implication between two Boolean variables that holds unconditionally
        struct Implication {
            std::uint32_t antecedent, consequent;
            ModelBoolConnectiveOpcode opcode;
            IntPropLevel ipl;
        };
        /// Return the implications that a compile of \a model with \a options
        /// has right before lowering preparation
        static std::vector<Implication>
        implications(const Gecode::Model& model, const ModelCompileOptions& options) {
            namespace Terminal = ModelDetail::BoolConnectiveTerminal;
            std::vector<Implication> rows;
            const CompiledModel compiled = model.compile(options);
            if (!ModelDetail::Access::store(compiled))
                return rows;
            const auto& store = Inspector::store(compiled);
            for (std::uint32_t i : ModelSupport::operation_records(store, ModelDetail::OperationKind::BoolConnective)) {
                const auto& r = store.core->connectives[i];
                const bool left = r.opcode == ModelBoolConnectiveOpcode::LeftImp;
                if ((!left && r.opcode != ModelBoolConnectiveOpcode::RightImp) ||
                    (r.terminals & (Terminal::left_literal | Terminal::right_literal)) != 0 ||
                    (r.terminals & Terminal::result_literal) == 0 || r.result != 1)
                    continue;
                rows.push_back(
                    {left ? r.right : r.left, left ? r.left : r.right, r.opcode, static_cast<IntPropLevel>(r.ipl)});
            }
            return rows;
        }
        static bool
        retained(const Gecode::Model& model, std::size_t count) {
            return implications(model, enabled()).size() == count;
        }

    public:
        ImplicationChains() : Test::Base("Model::Compile::Optional::ImplicationChain") {}
        bool
        run() override {
            Gecode::Model mixed;
            BoolRef m0 = mixed.bool_var();
            BoolAux m1 = mixed.bool_aux(), m2 = mixed.bool_aux();
            BoolRef m3 = mixed.bool_var();
            left_implication(mixed, m0, m1, IPL_DOM);
            right_implication(mixed, m1, m2, IPL_DOM);
            left_implication(mixed, m2, m3, IPL_DOM);
            output(mixed, m0);
            output(mixed, m3);
            const auto rows = implications(mixed, enabled());
            if (!check(rows.size() == 1 && rows[0].antecedent == 0 && rows[0].consequent == 3,
                       "the mixed chain collapses to b0 -> b3") ||
                !check(keeps_solutions(mixed, enabled(), disabled(), {}, {m0, m3}),
                       "the mixed chain keeps solutions") ||
                !check(rows[0].opcode == ModelBoolConnectiveOpcode::LeftImp && rows[0].ipl == IPL_DOM,
                       "the collapsed implication keeps the first form and level"))
                return false;
            if (!check(implications(chain(), preset(ModelCompileLevel::Advanced)).size() == 1,
                       "O2 collapses the chain to one implication"))
                return false;

            Gecode::Model fan_out;
            auto fo = fan_out.bool_auxs(4);
            right_implication(fan_out, fo[0], fo[1]);
            right_implication(fan_out, fo[1], fo[2]);
            right_implication(fan_out, fo[1], fo[3]);
            if (!retained(fan_out, 3))
                return false;
            Gecode::Model fan_in;
            auto fi = fan_in.bool_auxs(4);
            right_implication(fan_in, fi[0], fi[2]);
            right_implication(fan_in, fi[1], fi[2]);
            right_implication(fan_in, fi[2], fi[3]);
            if (!retained(fan_in, 3))
                return false;
            Gecode::Model cycle;
            auto cy = cycle.bool_auxs(3);
            right_implication(cycle, cy[0], cy[1]);
            right_implication(cycle, cy[1], cy[2]);
            right_implication(cycle, cy[2], cy[0], IPL_DOM);
            if (!retained(cycle, 3))
                return false;
            Gecode::Model rooted_cycle;
            const BoolRef root = rooted_cycle.bool_var();
            auto rc = rooted_cycle.bool_auxs(2);
            right_implication(rooted_cycle, root, rc[0]);
            right_implication(rooted_cycle, rc[0], rc[1]);
            right_implication(rooted_cycle, rc[1], root);
            output(rooted_cycle, root);
            if (!retained(rooted_cycle, 3))
                return false;
            Gecode::Model fixed;
            BoolRef fa = fixed.bool_var(), fc = fixed.bool_var();
            BoolAux fb = fixed.bool_aux(0, 0);
            right_implication(fixed, fa, fb);
            right_implication(fixed, fb, fc);
            if (!retained(fixed, 2))
                return false;
            Gecode::Model levels;
            auto lv = levels.bool_auxs(3);
            right_implication(levels, lv[0], lv[1], IPL_BND);
            right_implication(levels, lv[1], lv[2], IPL_DOM);
            if (!retained(levels, 2))
                return false;
            Gecode::Model variable_result;
            auto vr = variable_result.bool_vars(5);
            rel(variable_result, vr[0], BOT_IMP, vr[1], vr[3]);
            rel(variable_result, vr[1], BOT_IMP, vr[2], vr[4]);
            if (!check(implications(variable_result, enabled()).empty(),
                       "an implication with a variable result is not a chain link"))
                return false;

            Gecode::Model observed;
            auto v = observed.bool_vars(3);
            right_implication(observed, v[0], v[1]);
            right_implication(observed, v[1], v[2]);
            if (!retained(observed, 2))
                return false;
            Gecode::Model branched;
            auto aux = branched.bool_auxs(3);
            right_implication(branched, aux[0], aux[1]);
            right_implication(branched, aux[1], aux[2]);
            branch(branched, aux[1], BOOL_VAL_MIN());
            if (!retained(branched, 2))
                return false;
            Gecode::Model separated;
            BoolRef separated_first = separated.bool_var();
            BoolAux separated_middle = separated.bool_aux();
            BoolRef separated_last = separated.bool_var();
            right_implication(separated, separated_first, separated_middle);
            post(separated, "barrier", {}, ModelPropagatorCallback([](ModelPropagatorContext&) {}));
            right_implication(separated, separated_middle, separated_last);
            output(separated, separated_first);
            output(separated, separated_last);
            if (!retained(separated, 2))
                return false;

            return check(implications(chain(), disabled(ModelCompileLevel::Full)).size() == 3,
                         "a disabled pass keeps every link at O3") &&
                   check(implications(chain(), enabled(ModelCompileLevel::Direct)).size() == 1,
                         "an enabled pass collapses the chain at O0");
        }
    } implication_chains;

    /// Return O3 options with the auto-table pass disabled
    ModelCompileOptions
    without_auto_table() {
        ModelCompileOptions options;
        options.level = ModelCompileLevel::Full;
        options.disable_passes = {"auto-table"};
        return options;
    }

    /// The auto-table pass replaces small eligible components by tables
    class AutoTableAdmission : public Test::Base {
    public:
        AutoTableAdmission() : Test::Base("Model::Compile::Optional::AutoTable::Admission") {}
        bool
        run() override {
            const auto off = without_auto_table();
            Gecode::Model source;
            auto x = source.int_vars(2, 0, 1);
            auto z = source.int_aux(0, 2);
            linear(source, IntArgs({1, 1, -1}), std::vector<Gecode::Model::IntExpr>{x[0], x[1], z}, IRT_EQ, 0);
            rel(source, z == 1);
            output(source, x);
            branch(source, std::vector<Gecode::Model::IntExpr>{x[0], x[1], z}, INT_VAR_NONE(), INT_VAL_MIN());
            const auto tabled = source.compile(ModelCompileLevel::Full);
            const std::vector<IntRef> x_projection(x.begin(), x.end());
            if (!check(diagnostics(tabled).auto_tables != 0, "the sum gets a table") ||
                !check(solution_set(source.compile(off), x_projection, {}) == solution_set(tabled, x_projection, {}),
                       "the sum table keeps the solutions"))
                return false;

            ModelCompileOptions named;
            named.level = ModelCompileLevel::Direct;
            named.enable_passes = {"auto-table"};
            if (!check(diagnostics(source.compile(named)).auto_tables != 0, "the pass is selectable at O0"))
                return false;

            Gecode::Model boolean;
            auto bits = boolean.bool_vars(2);
            auto parity = boolean.bool_aux();
            rel(boolean, bits[0], BOT_XOR, bits[1], parity);
            rel(boolean, parity, IRT_EQ, 1);
            output(boolean, bits);
            branch(boolean, bits, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            const auto boolean_on = boolean.compile(ModelCompileLevel::Full);
            const std::vector<BoolRef> bit_projection(bits.begin(), bits.end());
            if (!check(diagnostics(boolean_on).auto_tables != 0, "the Boolean component gets a table") ||
                !check(solution_set(boolean.compile(off), {}, bit_projection) ==
                           solution_set(boolean_on, {}, bit_projection),
                       "the Boolean table keeps the solutions"))
                return false;

            // Member is not domain consistent, so its acyclic network keeps the table that fixes x.
            Gecode::Model member_shape;
            auto member_x = member_shape.int_var(0, 1);
            auto member_other = member_shape.int_var(2, 3);
            auto member_y = member_shape.int_var(0, 1);
            member(member_shape, {member_x, member_other}, member_y);
            rel(member_shape, member_y == 0);
            branch(member_shape, {member_x, member_other, member_y}, INT_VAR_NONE(), INT_VAL_MIN());
            const auto member_on = member_shape.compile(ModelCompileLevel::Full);
            auto member_root = member_on.root();
            if (diagnostics(member_on).auto_tables == 0 || member_root->status() == SS_FAILED ||
                !member_root->var(member_x).assigned() || member_root->var(member_x).val() != 0)
                return false;

            Gecode::Model black_hole;
            auto cards = black_hole.int_vars(2, 1, 52);
            auto ranks = black_hole.int_auxs(2, 1, 13);
            IntArgs rank_of(52);
            for (int i = 0; i < 52; i++)
                rank_of[i] = i % 13 + 1;
            element(black_hole, rank_of, cards[0], -1, ranks[0]);
            element(black_hole, rank_of, cards[1], -1, ranks[1]);
            TupleSet adjacency(2);
            for (int a = 1; a <= 13; a++)
                for (int b = 1; b <= 13; b++)
                    if (std::abs(a - b) == 1 || std::abs(a - b) == 12)
                        adjacency.add(IntArgs({a, b}));
            adjacency.finalize();
            extensional(black_hole, {ranks[0], ranks[1]}, adjacency);
            auto neutral = black_hole.int_aux(0, 0);
            rel(black_hole, cards[0] + neutral >= 1);
            output(black_hole, cards);
            branch(black_hole, cards, INT_VAR_NONE(), INT_VAL_MIN());
            const auto black_off = black_hole.compile(off);
            const auto black_on = black_hole.compile(ModelCompileLevel::Full);
            const std::vector<IntRef> card_projection(cards.begin(), cards.end());
            std::vector<std::vector<int>> expected_black_hole;
            for (int a = 1; a <= 52; a++)
                for (int b = 1; b <= 52; b++) {
                    const int distance = std::abs((a - 1) % 13 - (b - 1) % 13);
                    if (distance == 1 || distance == 12)
                        expected_black_hole.push_back({a, b});
                }
            return check(diagnostics(black_on).auto_tables != 0, "black-hole gets a table") &&
                   check(solution_set(black_off, card_projection, {}) == expected_black_hole &&
                             solution_set(black_on, card_projection, {}) == expected_black_hole,
                         "black-hole keeps the solutions");
        }
    } auto_table_admission;

    /// Overlapping components each get a table
    class AutoTableOverlap : public Test::Base {
    public:
        AutoTableOverlap() : Test::Base("Model::Compile::Optional::AutoTable::Overlap") {}
        bool
        run() override {
            const auto off = without_auto_table();
            Gecode::Model kakuro;
            auto cells = kakuro.int_auxs(5, 1, 9);
            auto shared_cell = kakuro.keep(cells[1]);
            auto horizontal_total = kakuro.int_aux(6, 6);
            auto vertical_total = kakuro.int_aux(7, 7);
            std::vector<Gecode::Model::IntExpr> horizontal{cells[0], cells[1], cells[2]};
            std::vector<Gecode::Model::IntExpr> vertical{cells[1], cells[3], cells[4]};
            distinct(kakuro, horizontal);
            linear(kakuro, IntArgs({1, 1, 1, -1}),
                   std::vector<Gecode::Model::IntExpr>{cells[0], cells[1], cells[2], horizontal_total}, IRT_EQ, 0);
            distinct(kakuro, vertical);
            linear(kakuro, IntArgs({1, 1, 1, -1}),
                   std::vector<Gecode::Model::IntExpr>{cells[1], cells[3], cells[4], vertical_total}, IRT_EQ, 0);
            output(kakuro, shared_cell);
            branch(kakuro, {shared_cell}, INT_VAR_NONE(), INT_VAL_MIN());
            const std::vector<IntRef> cell_projection{shared_cell};
            const auto kakuro_off = kakuro.compile(off);
            const auto kakuro_on = kakuro.compile(ModelCompileLevel::Full);
            return check(diagnostics(kakuro_on).auto_tables != 0, "kakuro gets tables") &&
                   check(solution_set(kakuro_off, cell_projection, {}) == solution_set(kakuro_on, cell_projection, {}),
                         "kakuro keeps the solutions");
        }
    } auto_table_overlap;

    /// Components that a table would not improve stay as they are
    class AutoTableRejection : public Test::Base {
    public:
        AutoTableRejection() : Test::Base("Model::Compile::Optional::AutoTable::Rejection") {}
        bool
        run() override {
            const auto off = without_auto_table();
            // Steelmillslab: an acyclic network of retained variables gains nothing.
            Gecode::Model implication_shape;
            auto ix = implication_shape.int_vars(2, 0, 9);
            auto ib = implication_shape.bool_vars(2);
            rel(implication_shape, ib[0] || ib[1]);
            rel(implication_shape, ix[0] == 0, imp(ib[0]));
            rel(implication_shape, ix[1] != 0, imp(ib[1]));
            branch(implication_shape, ix, INT_VAR_NONE(), INT_VAL_MIN());
            branch(implication_shape, ib, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            const auto implication_off = implication_shape.compile(off);
            const auto implication_on = implication_shape.compile(ModelCompileLevel::Full);
            const std::vector<IntRef> ix_projection(ix.begin(), ix.end());
            const std::vector<BoolRef> ib_projection(ib.begin(), ib.end());
            return check(diagnostics(implication_on).auto_tables == 0, "steelmillslab gets no table") &&
                   check(solution_set(implication_off, ix_projection, ib_projection) ==
                             solution_set(implication_on, ix_projection, ib_projection),
                         "steelmillslab keeps the solutions");
        }
    } auto_table_rejection;

    /// Helpers, views and dead variables at the component boundary
    class AutoTableBoundaries : public Test::Base {
    public:
        AutoTableBoundaries() : Test::Base("Model::Compile::Optional::AutoTable::Boundaries") {}
        bool
        run() override {
            const auto off = without_auto_table();
            // Count legalization appends helpers after authored retention metadata.
            Gecode::Model late_helpers;
            auto counted = late_helpers.keep(late_helpers.int_aux(0, 0));
            auto value = late_helpers.int_var(0, 0);
            auto total = late_helpers.int_var(1, 1);
            auto present = late_helpers.keep(late_helpers.bool_aux(1, 1));
            Gecode::count(late_helpers, {counted}, value, IRT_EQ, total, eqv(present));
            Gecode::count(late_helpers, std::vector<Gecode::Model::OptionalIntExpr>{{counted, present}}, value, IRT_EQ,
                          total);
            for (const auto& compiled :
                 {late_helpers.compile(ModelCompileLevel::Direct), late_helpers.compile(ModelCompileLevel::Full)}) {
                auto root = compiled.root();
                if (root->status() == SS_FAILED || !root->var(counted).assigned() || !root->var(present).assigned() ||
                    root->var(counted).val() != 0 || root->var(present).val() != 1)
                    return false;
            }

            Gecode::Model compacted_boundary;
            auto cbx = compacted_boundary.int_var(0, 1);
            auto cbb = compacted_boundary.bool_var();
            auto cbi = compacted_boundary.int_var(0, 1);
            auto cbn = compacted_boundary.bool_aux();
            auto cbj = compacted_boundary.int_aux(0, 1);
            channel(compacted_boundary, cbb, cbi);
            flatzinc_bool2int(compacted_boundary, cbn, cbj, IPL_DOM);
            rel(compacted_boundary, cbx == cbi);
            rel(compacted_boundary, cbi + cbj == 1);
            auto dead = compacted_boundary.int_aux(0, 1);
            (void)dead;
            output(compacted_boundary, cbx);
            output(compacted_boundary, cbb);
            branch(compacted_boundary, {cbx}, INT_VAR_NONE(), INT_VAL_MIN());
            branch(compacted_boundary, {cbb}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            const auto compacted_off = compacted_boundary.compile(off);
            const auto compacted_on = compacted_boundary.compile(ModelCompileLevel::Full);
            const std::vector<std::vector<int>> compacted_solutions{{0, 0}, {1, 1}};
            if (!check(diagnostics(compacted_on).auto_tables != 0, "the table absorbs the bool2int view") ||
                !check(solution_set(compacted_off, {cbx}, {cbb}) == compacted_solutions &&
                           solution_set(compacted_on, {cbx}, {cbb}) == compacted_solutions,
                       "both compiles keep the solutions"))
                return false;

            Gecode::Model alias_dead;
            auto adx = alias_dead.int_vars(2, 0, 1);
            auto adz = alias_dead.int_aux(0, 2);
            rel(alias_dead, adx[0] == adx[1]);
            linear(alias_dead, IntArgs({1, 1, -1}), std::vector<Gecode::Model::IntExpr>{adx[0], adx[1], adz}, IRT_EQ,
                   0);
            rel(alias_dead, adz == 2);
            auto dead_chain = alias_dead.int_auxs(4, 0, 1);
            for (int i = 0; i < 3; i++)
                rel(alias_dead, dead_chain[i] <= dead_chain[i + 1]);
            output(alias_dead, adx[0]);
            branch(alias_dead, {adx[0]}, INT_VAR_NONE(), INT_VAL_MIN());
            const auto alias_dead_on = alias_dead.compile(ModelCompileLevel::Full);
            const auto alias_dead_off = alias_dead.compile(off);
            const std::vector<std::vector<int>> alias_dead_solutions{{1}};

            // An assignment constrains its variable, so the table keeps it.
            Gecode::Model assigned;
            auto ax = assigned.int_var(0, 3);
            auto at = assigned.int_aux(0, 1);
            rel(assigned, ax - at <= 0);
            assign(assigned, at, INT_ASSIGN_MIN());
            branch(assigned, {ax}, INT_VAR_NONE(), INT_VAL_MIN());
            ModelCompileOptions direct_tables(ModelCompileLevel::Direct);
            direct_tables.enable_passes = {"auto-table"};
            if (!check(solution_count(assigned.compile(direct_tables)) == 1, "an assigned auxiliary stays assigned"))
                return false;
            return !(solution_set(alias_dead_on, {adx[0]}, {}) != alias_dead_solutions ||
                     solution_set(alias_dead_off, {adx[0]}, {}) != alias_dead_solutions ||
                     diagnostics(alias_dead_on).auto_tables == 0);
        }
    } auto_table_boundaries;

    class AutoTableCustomBarrier : public Test::Base {
    public:
        AutoTableCustomBarrier() : Test::Base("Model::Compile::Optional::AutoTable::CustomBarrier") {}
        bool
        run() override {
            auto compile = [](bool enabled, const std::shared_ptr<int>& observed) {
                Gecode::Model model;
                IntRef x = model.int_var(0, 2), z = model.int_var(0, 2);
                rel(model, x + z == 2);
                post(model, "auto-table-barrier", {{x}},
                     ModelPropagatorCallback([observed](ModelPropagatorContext& context) {
                         context.home().status();
                         *observed = context.int_var(0).max();
                     }));
                rel(model, z == 2);
                ModelCompileOptions options;
                options.level = ModelCompileLevel::Direct;
                if (enabled)
                    options.enable_passes = {"auto-table"};
                return model.compile(options);
            };
            auto off_observed = std::make_shared<int>(-1);
            auto on_observed = std::make_shared<int>(-1);
            CompiledModel off = compile(false, off_observed);
            CompiledModel on = compile(true, on_observed);
            if (off.root()->status() == SS_FAILED || on.root()->status() == SS_FAILED || *off_observed != 2 ||
                *on_observed != *off_observed || diagnostics(on).auto_tables != 0)
                return false;

            Gecode::Model barrier_free;
            IntRef x = barrier_free.int_var(0, 2), z = barrier_free.int_var(0, 2);
            rel(barrier_free, x + z == 2);
            rel(barrier_free, z == 2);
            output(barrier_free, x);
            ModelCompileOptions options;
            options.level = ModelCompileLevel::Direct;
            options.enable_passes = {"auto-table"};
            return diagnostics(barrier_free.compile(options)).auto_tables != 0;
        }
    } auto_table_custom_barrier;

#ifdef GECODE_HAS_SET_VARS
    class AutoTableCardinality : public Test::Base {
    public:
        AutoTableCardinality() : Test::Base("Model::Compile::Optional::AutoTable::Cardinality") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(2, 0, 1);
            auto z = model.int_var(0, 2);
            linear(model, IntArgs({1, 1, -1}), std::vector<IntRef>{x[0], x[1], z}, IRT_EQ, 0);
            rel(model, z == 1);
            auto empty = model.set_var(IntSet(), IntSet());
            cardinality(model, empty, z);
            output(model, x);
            branch(model, {x[0], x[1], z}, INT_VAR_NONE(), INT_VAL_MIN());
            for (bool enabled : {false, true}) {
                ModelCompileOptions options;
                options.level = ModelCompileLevel::Full;
                if (!enabled)
                    options.disable_passes = {"auto-table"};
                const auto compiled = model.compile(options);
                if (compiled.root()->status() != SS_FAILED)
                    return false;
            }
            return true;
        }
    } auto_table_cardinality;
#endif

    class DistinctCliquePass : public Test::Base {
        static ModelCompileOptions
        options(unsigned int minimum = 3) {
            ModelCompileOptions result;
            result.level = ModelCompileLevel::Direct;
            result.enable_passes = {"distinct-clique"};
            model_set_distinct_clique_min_size(result, minimum);
            return result;
        }
        static void
        complete(Gecode::Model& model, Gecode::Model::IntRefArray x) {
            for (std::size_t i = 0; i < x.size(); i++)
                for (std::size_t j = i + 1; j < x.size(); j++)
                    rel(model, x[i] != x[j]);
        }

    public:
        DistinctCliquePass() : Test::Base("Model::Compile::Optional::DistinctClique") {}
        bool
        run() override {
            Gecode::Model target;
            auto x = target.int_vars(4, 0, 3);
            complete(target, x);
            branch(target, x, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel direct = target.compile(ModelCompileLevel::Direct);
            const auto target_variables = handles(x);
            if (solution_count(direct) != 24 ||
                !check(keeps_solutions(target, ModelCompileLevel::Full, ModelCompileLevel::Direct, target_variables),
                       "O3 keeps the clique solutions") ||
                diagnostics(target.compile(options())).distinct_cliques == 0 ||
                !check(keeps_solutions(target, options(), ModelCompileLevel::Direct, target_variables),
                       "the pass keeps the clique solutions"))
                return false;

            Gecode::Model affine;
            auto a = affine.int_vars(3, -3, 3);
            rel(affine, a[0] + 1 != a[1] + 2);
            rel(affine, a[0] + 1 != a[2] - 1);
            rel(affine, a[1] + 2 != a[2] - 1);
            branch(affine, a, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel affine_rewritten = affine.compile(options());
            if (diagnostics(affine_rewritten).distinct_cliques == 0 ||
                !check(keeps_solutions(affine, options(), ModelCompileLevel::Direct, handles(a)),
                       "the affine clique keeps the solutions"))
                return false;

            Gecode::Model overlap;
            auto o = overlap.int_vars(5, 0, 4);
            for (std::size_t i = 0; i < 4; i++)
                for (std::size_t j = i + 1; j < 4; j++)
                    rel(overlap, o[i] != o[j]);
            rel(overlap, o[0] != o[4]);
            rel(overlap, o[1] != o[4]);
            branch(overlap, o, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel overlap_rewritten = overlap.compile(options());
            if (diagnostics(overlap_rewritten).distinct_cliques == 0 ||
                !check(keeps_solutions(overlap, options(), ModelCompileLevel::Direct, handles(o)),
                       "the overlapping clique keeps the solutions"))
                return false;

            // Each row and each column of a Latin square becomes one distinct.
            Gecode::Model latin;
            auto cells = latin.int_vars(64, 1, 8);
            for (std::size_t i = 0; i < 8; i++)
                for (std::size_t j = 0; j < 8; j++)
                    for (std::size_t k = j + 1; k < 8; k++) {
                        rel(latin, cells[8 * i + j] != cells[8 * i + k]);
                        rel(latin, cells[8 * j + i] != cells[8 * k + i]);
                    }
            const auto latin_rewritten = latin.compile(options());
            if (!check(diagnostics(latin_rewritten).distinct_cliques == 16 &&
                           diagnostics(latin_rewritten).replaced_disequalities == 448,
                       "a Latin square becomes its rows and columns"))
                return false;

            Gecode::Model incomplete;
            auto q = incomplete.int_vars(4, 0, 3);
            for (std::size_t i = 0; i < q.size(); i++)
                for (std::size_t j = i + 1; j < q.size(); j++)
                    if (!(i == 2 && j == 3))
                        rel(incomplete, q[i] != q[j]);
            branch(incomplete, q, INT_VAR_NONE(), INT_VAL_MIN());
            if (diagnostics(incomplete.compile(options(4))).distinct_cliques != 0)
                return false;

            Gecode::Model below;
            auto b = below.int_vars(3, 0, 2);
            complete(below, b);
            branch(below, b, INT_VAR_NONE(), INT_VAL_MIN());
            if (diagnostics(below.compile(options(4))).distinct_cliques != 0)
                return false;

            Gecode::Model unsupported;
            auto u = unsupported.int_vars(3, 0, 2);
            rel(unsupported, u[0] + u[1] != u[2]);
            branch(unsupported, u, INT_VAR_NONE(), INT_VAL_MIN());
            if (!check(keeps_solutions(unsupported, options(), ModelCompileLevel::Direct, handles(u)),
                       "an unsupported disequality keeps the solutions"))
                return false;

            Gecode::Model inconsistent;
            auto z = inconsistent.int_vars(3, -2, 2);
            rel(inconsistent, z[0] != z[1]);
            rel(inconsistent, z[0] != z[2]);
            rel(inconsistent, z[1] != z[2] + 1);
            branch(inconsistent, z, INT_VAR_NONE(), INT_VAL_MIN());
            if (!check(keeps_solutions(inconsistent, options(), ModelCompileLevel::Direct, handles(z)),
                       "an inconsistent offset keeps the solutions"))
                return false;

            Gecode::Model parallel;
            auto p = parallel.int_vars(3, 0, 2);
            rel(parallel, p[0] != p[1]);
            rel(parallel, p[0] != p[1]);
            rel(parallel, p[0] != p[2]);
            rel(parallel, p[1] != p[2]);
            branch(parallel, p, INT_VAR_NONE(), INT_VAL_MIN());
            if (!check(keeps_solutions(parallel, options(), ModelCompileLevel::Direct, handles(p)),
                       "parallel disequalities keep the solutions"))
                return false;

            Gecode::Model idempotent;
            auto d = idempotent.int_vars(3, 0, 2);
            distinct(idempotent, d);
            branch(idempotent, d, INT_VAR_NONE(), INT_VAL_MIN());
            if (diagnostics(idempotent.compile(options())).distinct_cliques != 0)
                return false;

            Gecode::Model barrier;
            auto c = barrier.int_vars(3, 0, 2);
            rel(barrier, c[0] != c[1]);
            post(barrier, "clique-barrier", {}, ModelPropagatorCallback([](ModelPropagatorContext&) {}));
            rel(barrier, c[0] != c[2]);
            rel(barrier, c[1] != c[2]);
            branch(barrier, c, INT_VAR_NONE(), INT_VAL_MIN());
            if (diagnostics(barrier.compile(options())).distinct_cliques != 0)
                return false;

            ModelCompileOptions disabled;
            disabled.level = ModelCompileLevel::Full;
            disabled.disable_passes = {"distinct-clique"};
            if (diagnostics(target.compile(disabled)).distinct_cliques != 0)
                return false;
            return rejects<ModelInvalidArgument>(target, [] { (void)options(1); });
        }
    } distinct_clique_pass;

    class PairwiseSudokuPasses : public Test::Base {
        static Gecode::Model
        model() {
            constexpr int width = 4;
            Gecode::Model result;
            auto cells = result.int_vars(width * width, 1, width);
            auto post_group = [&](const std::vector<IntRef>& group) {
                for (std::size_t i = 0; i < group.size(); i++)
                    for (std::size_t j = i + 1; j < group.size(); j++)
                        rel(result, group[i] != group[j]);
            };
            for (int row = 0; row < width; row++) {
                std::vector<IntRef> group;
                group.reserve(width);
                for (int column = 0; column < width; column++)
                    group.push_back(cells[row * width + column]);
                post_group(group);
            }
            for (int column = 0; column < width; column++) {
                std::vector<IntRef> group;
                group.reserve(width);
                for (int row = 0; row < width; row++)
                    group.push_back(cells[row * width + column]);
                post_group(group);
            }
            for (int block_row = 0; block_row < width; block_row += 2)
                for (int block_column = 0; block_column < width; block_column += 2) {
                    std::vector<IntRef> group;
                    for (int row = block_row; row < block_row + 2; row++)
                        for (int column = block_column; column < block_column + 2; column++)
                            group.push_back(cells[row * width + column]);
                    post_group(group);
                }
            // Normalization folds the givens out of their disequalities, so the
            // blank rows remain cliques.
            constexpr int givens[] = {1, 2, 3, 4, 3, 4, 1, 2};
            for (int i = 0; i < 2 * width; i++)
                rel(result, cells[i] == givens[i]);
            branch(result, cells, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
            return result;
        }
        /// Return the root status and the solutions on the branched cells of \a model
        static std::pair<SpaceStatus, std::vector<ModelSupport::Solution>>
        semantics(const CompiledModel& model) {
            return {model.root()->status(), solution_set(model)};
        }

    public:
        PairwiseSudokuPasses() : Test::Base("Model::Compile::Optional::DistinctClique::PairwiseSudoku") {}
        bool
        run() override {
            Gecode::Model sudoku = model();
            CompiledModel direct = sudoku.compile(ModelCompileLevel::Direct);
            CompiledModel basic = sudoku.compile(ModelCompileLevel::Basic);
            CompiledModel advanced = sudoku.compile(ModelCompileLevel::Advanced);
            CompiledModel full = sudoku.compile(ModelCompileLevel::Full);

            ModelCompileOptions no_cse;
            no_cse.level = ModelCompileLevel::Full;
            no_cse.disable_passes = {"cse"};
            CompiledModel preserved = sudoku.compile(no_cse);
            ModelCompileOptions no_clique;
            no_clique.level = ModelCompileLevel::Full;
            no_clique.disable_passes = {"distinct-clique"};
            CompiledModel unrecovered = sudoku.compile(no_clique);
            ModelCompileOptions high_threshold;
            high_threshold.level = ModelCompileLevel::Full;
            model_set_distinct_clique_min_size(high_threshold, 5);
            CompiledModel suppressed = sudoku.compile(high_threshold);

            if (basic.report().common_operations != 0 || advanced.report().common_operations == 0 ||
                preserved.report().common_operations != 0 || diagnostics(full).distinct_cliques == 0 ||
                diagnostics(unrecovered).distinct_cliques != 0 || diagnostics(suppressed).distinct_cliques != 0)
                return false;

            const auto expected = semantics(direct);
            for (const CompiledModel* candidate : {&basic, &advanced, &full})
                if (semantics(*candidate) != expected)
                    return false;
            return true;
        }
    } pairwise_sudoku_passes;

    class BasicAliasLiveness : public Test::Base {
    public:
        BasicAliasLiveness() : Test::Base("Model::Compile::Optional::Liveness::Aliasing") {}
        bool
        run() override {
            Gecode::Model source;
            auto x = source.int_vars(3, 0, 2);
            (void)source.int_aux(0, 2);
            rel(source, x[0] == x[1]);
            rel(source, x[1] == x[2]);
            Gecode::Model child(source);
            branch(child, {x[0], x[1], x[2]}, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel compiled = child.compile();
            if (compiled.report().aliases == 0)
                return false;
            std::unique_ptr<ModelSpace> root = compiled.root();
            if (root->var(x[0]).min() != 0 || root->var(x[1]).max() != 2 || root->var(x[2]).max() != 2)
                return false;
            return solution_count(compiled) == 3 &&
                   check(keeps_solutions(child, ModelCompileLevel::Basic, ModelCompileLevel::Direct, handles(x)),
                         "aliasing keeps the solutions");
        }
    } basic_alias_liveness;

    /// Return a merit that depends on the position \a i of the variable.
    double
    position_merit(const Space&, BoolVar, int i) {
        return i;
    }

    /// Aliasing merges Booleans related by an unreified equality, as it
    /// merges integers, and stops at the same identity barriers.
    class BasicBoolAliasing : public Test::Base {
        /// Return whether \a model has the same solutions on \a booleans at O1 as at O0.
        static bool
        aliasing_keeps_solutions(const Gecode::Model& model, const std::vector<BoolRef>& booleans) {
            return keeps_solutions(model, ModelCompileLevel::Basic, ModelCompileLevel::Direct, {}, booleans);
        }

        /// Merging leaves one variable that both handles read back.
        bool
        merges() {
            Gecode::Model model;
            auto b = model.bool_vars(2);
            rel(model, b[0], IRT_EQ, b[1]);
            branch(model, {b[0], b[1]}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            CompiledModel direct = model.compile(ModelCompileLevel::Direct);
            CompiledModel basic = model.compile(ModelCompileLevel::Basic);
            if (!check(direct.report().aliases == 0 && basic.report().aliases != 0, "only O1 merges"))
                return false;
            DFS<ModelSpace> search(basic.root().get());
            std::vector<unsigned char> values;
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                const auto read = solution->values({b[1], b[0]});
                if (!check(read[0] == read[1], "both handles read the merged variable"))
                    return false;
                values.push_back(read[0]);
            }
            return check(values == std::vector<unsigned char>({0, 1}), "the merged variable takes both values");
        }

        /// Output arrays and branchings with functions keep their Booleans.
        bool
        keeps_barriers() {
            Gecode::Model model;
            auto shown = model.bool_vars(2);
            auto ranked = model.bool_vars(2);
            auto plain = model.bool_vars(4);
            output(model, shown);
            branch(model, ranked, BOOL_VAR_MERIT_MAX(position_merit), BOOL_VAL_MIN());
            branch(model, plain, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            rel(model, shown[0], IRT_EQ, plain[0]);
            rel(model, ranked[1], IRT_EQ, plain[1]);
            rel(model, plain[2], IRT_EQ, plain[3]);
            return check(model.compile(ModelCompileLevel::Basic).report().aliases == 1,
                         "only the equality without a barrier merges") &&
                   check(aliasing_keeps_solutions(
                             model, {shown[0], shown[1], ranked[0], ranked[1], plain[0], plain[1], plain[2], plain[3]}),
                         "the barriers keep the solutions");
        }

        /// Records over both merged variables repeat the merged one.
        bool
        merges_duplicates() {
            Gecode::Model model;
            auto b = model.bool_vars(2);
            BoolRef parity = model.bool_var();
            rel(model, b[0], IRT_EQ, b[1]);
            rel(model, b[0], BOT_XOR, b[1], parity);
            clause(model, BOT_OR, {b[0]}, {b[1]}, 1);
            branch(model, {b[0], b[1], parity}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            CompiledModel basic = model.compile(ModelCompileLevel::Basic);
            std::unique_ptr<ModelSpace> root = basic.root();
            return check(basic.report().aliases != 0, "the equality merges") &&
                   check(root->status() != SS_FAILED && root->var(parity).zero(), "the repeated xor is false") &&
                   check(solution_count(basic) == 2 && aliasing_keeps_solutions(model, {b[0], b[1], parity}),
                         "the solutions are kept");
        }

        /// A merge intersects the domains, and disjoint domains do not merge.
        bool
        intersects_domains() {
            Gecode::Model model;
            BoolRef fixed = model.bool_var(1, 1);
            BoolRef open = model.bool_var();
            rel(model, open, IRT_EQ, fixed);
            output(model, open);
            CompiledModel basic = model.compile(ModelCompileLevel::Basic);
            std::unique_ptr<ModelSpace> root = basic.root();
            if (!check(basic.report().aliases != 0, "the fixed side merges") ||
                !check(root->var(open).one() && root->var(fixed).one(), "both handles read the fixed value"))
                return false;
            Gecode::Model disjoint;
            BoolRef zero = disjoint.bool_var(0, 0);
            BoolRef one = disjoint.bool_var(1, 1);
            rel(disjoint, zero, IRT_EQ, one);
            CompiledModel kept = disjoint.compile(ModelCompileLevel::Basic);
            return check(kept.report().aliases == 0, "disjoint domains do not merge") &&
                   check(kept.root()->status() == SS_FAILED, "the kept equality fails");
        }

        /// Booleans of a linear whose coefficients could merge out of limits
        /// are not merged, so the model compiles as at O0.
        bool
        keeps_wide_rows() {
            Gecode::Model model;
            auto b = model.bool_vars(2);
            rel(model, b[0], IRT_EQ, 0);
            rel(model, b[0], IRT_EQ, b[1]);
            linear(model, IntArgs{1500000000, 1500000001}, Gecode::Model::BoolExprArgs{b[0], b[1]}, IRT_EQ, 0);
            branch(model, b, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            CompiledModel basic = model.compile(ModelCompileLevel::Basic);
            return check(basic.report().aliases == 0, "the wide row blocks the merge") &&
                   check(solution_count(basic) == 1 && aliasing_keeps_solutions(model, handles(b)),
                         "the solutions are kept");
        }

    public:
        BasicBoolAliasing() : Test::Base("Model::Compile::Optional::Liveness::BoolAliasing") {}
        bool
        run() override {
            return merges() && keeps_barriers() && merges_duplicates() && intersects_domains() && keeps_wide_rows();
        }
    } basic_bool_aliasing;

    /// Aliasing merges an auxiliary into an output integer, which represents
    /// the merged variable, but never merges two outputs, disjoint domains or
    /// the terms of a wide row.
    class BasicOutputAliasing : public Test::Base {
        static constexpr ModelCompileLevel optimizing[] = {ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                                                           ModelCompileLevel::Full};

        /// Return the options of \a level without auto-table, which could
        /// table these small models whole.
        static ModelCompileOptions
        untabled(ModelCompileLevel level) {
            ModelCompileOptions options(level);
            options.disable_passes = {"auto-table"};
            return options;
        }

        /// Return the sorted rendered output of the solutions of \a compiled.
        static std::vector<std::string>
        rendered_solutions(const CompiledModel& compiled) {
            std::vector<std::string> outputs;
            DFS<ModelSpace> search(compiled.root().get());
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                std::ostringstream text;
                compiled.render(text, *solution);
                outputs.push_back(text.str());
            }
            std::ranges::sort(outputs);
            return outputs;
        }

        /// Whether \a model renders and solves on \a x at every optimizing
        /// level as at O0, with \a aliases aliases.
        static bool
        keeps_outputs(const Gecode::Model& model, const std::vector<IntRef>& x, unsigned int aliases) {
            const auto expected = rendered_solutions(model.compile(ModelCompileLevel::Direct));
            for (ModelCompileLevel level : optimizing) {
                const CompiledModel compiled = model.compile(untabled(level));
                if (!check(compiled.report().aliases == aliases, "the expected equalities merge") ||
                    !check(rendered_solutions(compiled) == expected &&
                               keeps_solutions(model, untabled(level), ModelCompileLevel::Direct, x),
                           "the outputs and solutions are kept"))
                    return false;
            }
            return true;
        }

        /// An auxiliary with the smaller index, also used by a linear row and
        /// distinct, merges into the output cell it equals.
        static bool
        absorbs() {
            Gecode::Model model;
            const IntAux d = model.int_aux(1, 3);
            const auto x = model.int_vars(3, 0, 4);
            rel(model, d == x[1]);
            rel(model, x[0] + d <= 4);
            distinct(model, std::vector<Gecode::Model::IntExpr>{d, x[0], x[2]});
            output(model, x);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            const CompiledModel direct = model.compile(ModelCompileLevel::Direct);
            if (!check(direct.report().aliases == 0, "O0 keeps the auxiliary") || !keeps_outputs(model, handles(x), 1))
                return false;
            for (ModelCompileLevel level : optimizing) {
                const std::unique_ptr<ModelSpace> root = model.compile(untabled(level)).root();
                if (!check(root->var(x[1]).min() == 1 && root->var(x[1]).max() == 3,
                           "the output cell takes the domain of the auxiliary"))
                    return false;
            }
            return true;
        }

        /// Two output cells, disjoint domains, and the terms of a constraint or
        /// objective whose merged coefficient would leave the limits do not
        /// merge.
        static bool
        keeps_apart() {
            Gecode::Model outputs;
            const auto x = outputs.int_vars(2, 0, 2);
            const auto y = outputs.int_vars(2, 0, 2);
            rel(outputs, x[0] == y[1]);
            output(outputs, x);
            output(outputs, y);
            branch(outputs, x, INT_VAR_NONE(), INT_VAL_MIN());
            branch(outputs, y, INT_VAR_NONE(), INT_VAL_MIN());
            if (!keeps_outputs(outputs, {x[0], x[1], y[0], y[1]}, 0))
                return false;

            Gecode::Model disjoint;
            const IntAux high = disjoint.int_aux(3, 5);
            const auto z = disjoint.int_vars(2, 0, 2);
            rel(disjoint, high == z[0]);
            output(disjoint, z);
            for (ModelCompileLevel level : optimizing) {
                const CompiledModel compiled = disjoint.compile(untabled(level));
                if (!check(compiled.report().aliases == 0 && compiled.root()->status() == SS_FAILED,
                           "disjoint domains do not merge and the equality fails"))
                    return false;
            }

            Gecode::Model wide;
            const IntAux w = wide.int_aux(0, 1);
            const auto v = wide.int_vars(2, 0, 1);
            rel(wide, w == v[0]);
            linear(wide, IntArgs{1500000000, 1500000001}, std::vector<Gecode::Model::IntExpr>{w, v[0]}, IRT_EQ, 0);
            output(wide, v);
            branch(wide, v, INT_VAR_NONE(), INT_VAL_MIN());
            if (!keeps_outputs(wide, handles(v), 0))
                return false;

            Gecode::Model objective;
            const IntAux o = objective.int_aux(0, 1);
            const auto u = objective.int_vars(2, 0, 1);
            rel(objective, o == u[0]);
            minimize(objective, 1500000000 * o + 1500000001 * u[0]);
            output(objective, u);
            branch(objective, u, INT_VAR_NONE(), INT_VAL_MIN());
            return keeps_outputs(objective, handles(u), 0);
        }

    public:
        BasicOutputAliasing() : Test::Base("Model::Compile::Optional::Liveness::OutputAliasing") {}
        bool
        run() override {
            return absorbs() && keeps_apart();
        }
    } basic_output_aliasing;

    /// Normalization folds a variable that an unreified unary equality fixes
    /// into the other linear rows; O0 posts the rows as recorded.
    class NormalizationFixedEquality : public Test::Base {
        /// How a ruler fixes its first mark.
        enum class Fixing { Equality, Domain };

        /// Marks whose differences d[j] = x[j] - x[0] + value have distinct
        /// squares. Once coefficient*x[0] == coefficient*value fixes x[0],
        /// each difference folds to d[j] == x[j] and aliasing merges them.
        struct Ruler {
            static constexpr unsigned int differences = 3;
            Gecode::Model model;
            std::vector<IntRef> x;

            Ruler(int coefficient, int value, Fixing fixing) {
                x.push_back(fixing == Fixing::Domain ? model.int_var(value, value) : model.int_var(0, 6));
                for (unsigned int j = 1; j <= differences; j++)
                    x.push_back(model.int_var(0, 6));
                if (fixing == Fixing::Equality)
                    rel(model, coefficient * x[0] == coefficient * value);
                const IntArgs squares({0, 1, 4, 9, 16, 25, 36});
                std::vector<Gecode::Model::IntExpr> squared;
                for (unsigned int j = 1; j <= differences; j++) {
                    const IntAux square = model.int_aux(0, 36);
                    element(model, squares, expr(model, x[j] - x[0] + value), 0, square);
                    squared.emplace_back(square);
                }
                distinct(model, squared);
                branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            }
        };

        static constexpr ModelCompileLevel levels[] = {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                                       ModelCompileLevel::Advanced, ModelCompileLevel::Full};

        /// Return the propagators of the root of \a model at fixpoint.
        static unsigned int
        root_propagators(const CompiledModel& model) {
            const std::unique_ptr<ModelSpace> root = model.root();
            (void)root->status();
            return PropagatorGroup::all.size(*root);
        }

        /// Return the root propagators of \a model at \a level without
        /// auto-table, which could table the whole model.
        static unsigned int
        untabled_propagators(const Gecode::Model& model, ModelCompileLevel level) {
            ModelCompileOptions options(level);
            options.disable_passes = {"auto-table"};
            return root_propagators(model.compile(options));
        }

        static bool
        folds_differences(int coefficient, int value) {
            const Ruler folded(coefficient, value, Fixing::Equality);
            const Ruler reference(coefficient, value, Fixing::Domain);
            for (ModelCompileLevel level : levels) {
                const unsigned int saved = level == ModelCompileLevel::Direct ? 0 : Ruler::differences;
                if (!check(untabled_propagators(folded.model, level) + saved ==
                               untabled_propagators(reference.model, level),
                           "each folded difference saves its linear from O1 on") ||
                    !check(keeps_solutions(folded.model, level, ModelCompileLevel::Direct, folded.x),
                           "folding keeps the solutions"))
                    return false;
            }
            return check(solution_count(folded.model.compile()) != 0, "the ruler has solutions");
        }

        /// Whether \a model fails at the root at every level.
        static bool
        fails_everywhere(const Gecode::Model& model) {
            for (ModelCompileLevel level : levels)
                if (!check(model.compile(level).root()->status() == SS_FAILED, "an impossible equality still fails"))
                    return false;
            return true;
        }

        /// Whether \a model posts the same propagators at every level and
        /// keeps its solutions on \a x.
        static bool
        folds_nothing(const Gecode::Model& model, const std::vector<IntRef>& x) {
            const unsigned int direct = untabled_propagators(model, ModelCompileLevel::Direct);
            for (ModelCompileLevel level : levels)
                if (!check(untabled_propagators(model, level) == direct, "nothing folds") ||
                    !check(keeps_solutions(model, level, ModelCompileLevel::Direct, x), "the solutions stay"))
                    return false;
            return check(solution_count(model.compile()) != 0, "the model has solutions");
        }

        /// Return a model in which x[0] == \a value and x[1] - x[0] >= 1,
        /// with x[0] declared in \a domain.
        static Gecode::Model
        shifted(const IntSet& domain, int value) {
            Gecode::Model model;
            const IntRef x0 = model.int_var(domain), x1 = model.int_var(0, 6);
            rel(model, x0 == value);
            rel(model, x1 - x0 >= 1);
            return model;
        }

    public:
        NormalizationFixedEquality() : Test::Base("Model::Compile::Optional::Normalization::FixedUnaryEquality") {}
        bool
        run() override {
            if (!folds_differences(1, 0) || !folds_differences(3, 2))
                return false;
            Gecode::Model non_dividing;
            const auto y = non_dividing.int_vars(2, 0, 6);
            rel(non_dividing, 2 * y[0] == 3);
            rel(non_dividing, y[1] - y[0] >= 1);
            if (!fails_everywhere(non_dividing) || !fails_everywhere(shifted(IntSet(0, 6), 9)) ||
                !fails_everywhere(shifted(IntSet({0, 2}), 1)))
                return false;
            Gecode::Model reified;
            const auto r = reified.int_vars(2, 0, 6);
            rel(reified, r[0] == 0, eqv(reified.bool_var()));
            rel(reified, r[1] - r[0] >= 1);
            Gecode::Model wide;
            const IntRef w0 = wide.int_var(-6, 0), w1 = wide.int_var(0, 6);
            rel(wide, w0 == -2);
            // Folding w0 would take the right side beyond the limits.
            rel(wide, w1 + 2 * w0 <= Int::Limits::max - 1);
            if (!folds_nothing(reified, {r[0], r[1]}) || !folds_nothing(wide, {w0, w1}))
                return false;
            // The terms of a variable fold together, or their sum could overflow.
            Gecode::Model repeated;
            const IntRef v = repeated.int_var(0, 1);
            rel(repeated, v == 1);
            linear(repeated, IntArgs({1'500'000'000, -1'000'000'000, 1'500'000'000}), {v, v, v}, IRT_GQ,
                   -2'000'000'000);
            for (ModelCompileLevel level : levels)
                if (!check(solution_count(repeated.compile(level)) == 1, "repeated terms fold together"))
                    return false;
            return true;
        }
    } normalization_fixed_equality;

    class AdvancedNormalizationAndCse : public Test::Base {
    public:
        AdvancedNormalizationAndCse() : Test::Base("Model::Compile::Optional::Cse::Normalization") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(2, 0, 3);
            rel(model, x[0] + x[1] <= 3);
            rel(model, x[1] + x[0] <= 3);
            rel(model, x[0] + x[1] <= 2);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel compiled = model.compile(ModelCompileLevel::Advanced);
            if (compiled.report().common_operations == 0)
                return false;
            return solution_count(compiled) == 6 &&
                   check(keeps_solutions(model, ModelCompileLevel::Advanced, ModelCompileLevel::Direct, handles(x)),
                         "normalization and cse keep the solutions");
        }
    } advanced_normalization_and_cse;

    class AdvancedCseCollision : public Test::Base {
    public:
        AdvancedCseCollision() : Test::Base("Model::Compile::Optional::Cse::Collision") {}
        bool
        run() override {
            Gecode::Model model;
            IntRef x = model.int_var(0, 4096);
            for (int right = 0; right < 2048; right++)
                rel(model, x <= right);
            rel(model, x <= 1024);
            branch(model, {x}, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel compiled = model.compile(ModelCompileLevel::Advanced);
            return compiled.report().common_operations == 1 && compiled.operation_count() == 2049;
        }
    } advanced_cse_collision;

    class BasicRootRetention : public Test::Base {
    public:
        BasicRootRetention() : Test::Base("Model::Compile::Optional::Liveness::Roots") {}
        bool
        run() override {
            Gecode::Model model;
            IntRef callback = model.int_var(1, 1);
            IntRef objective = model.int_var(2, 2);
            IntRef shown = model.int_var(3, 3);
            IntRef decision = model.int_var(0, 3);
            (void)model.int_aux(0, 3);
            output_callback(model, "callback-root", {{callback}},
                            [callback](ModelOutputContext& context) { context.stream() << context.value(callback); });
            output(model, shown);
            minimize(model, objective);
            branch(model, {decision}, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel compiled = model.compile();
            if (compiled.report().dead_variables == 0)
                return false;
            std::unique_ptr<ModelSpace> root = compiled.root();
            std::ostringstream stream;
            compiled.render(stream, *root);
            if (stream.str() != "13" || root->var(callback).val() != 1 || root->var(objective).val() != 2 ||
                root->var(shown).val() != 3 || root->var(decision).min() != 0)
                return false;

            Gecode::Model source;
            auto integers = source.int_vars(3, 0, 1);
            (void)source.int_aux(0, 1);
            (void)source.bool_aux();
            BoolRef boolean = source.bool_var();
            (void)source.bool_aux();
            rel(source, integers[0] == integers[1]);
            Gecode::Model child(source);
            branch(child, {integers[0], integers[2]}, INT_VAR_NONE(), INT_VAL_MIN());
            branch(child, {boolean}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            CompiledModel mixed = child.compile();
            if (mixed.report().aliases == 0 || mixed.report().dead_variables == 0)
                return false;
            std::unique_ptr<ModelSpace> mixed_root = mixed.root();
            return !(mixed_root->var(integers[0]).min() != 0 || mixed_root->var(integers[1]).max() != 1 ||
                     mixed_root->var(integers[2]).min() != 0 || mixed_root->var(boolean).min() != 0);
        }
    } basic_root_retention;

    /// Return whether output segment \a segment of \a model is an integer
    /// grid with explicit row indexes rather than a stride
    bool
    explicit_grid(const CompiledModel& model, std::size_t segment) {
        const auto& declared = model.output_segments()[segment];
        return declared.kind == ModelOutputKind::IntGrid && declared.size() != 0 && declared.stride == 0;
    }

    class BasicStridedGrid : public Test::Base {
    public:
        BasicStridedGrid() : Test::Base("Model::Compile::Optional::Liveness::StridedGrid") {}
        bool
        run() override {
            Gecode::Model model;
            auto values = model.int_vars(15, 0, 14);
            output(model, model.matrix(values, 5, 3).slice(1, 4, 0, 3));
            for (unsigned int row = 0; row < 3; row++)
                for (unsigned int column = 1; column < 4; column++) {
                    const unsigned int index = row * 5 + column;
                    rel(model, values[index] == static_cast<int>(index));
                }
            // Root one row-gap variable independently of the grid.
            branch(model, {values[4]}, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel direct = model.compile(ModelCompileLevel::Direct);
            CompiledModel basic = model.compile();
            if (explicit_grid(basic, 0))
                return false;
            std::ostringstream direct_stream, basic_stream;
            direct.render(direct_stream, *direct.root());
            basic.render(basic_stream, *basic.root());
            return direct_stream.str() == "1 2 3\n6 7 8\n11 12 13" && basic_stream.str() == direct_stream.str() &&
                   basic.int_var_count() == 15;
        }
    } basic_strided_grid;

    class BasicOverlappingGrids : public Test::Base {
        /// Whether \a basic renders its root as \a model does at O0.
        static bool
        renders_like_direct(const Gecode::Model& model, const CompiledModel& basic) {
            const CompiledModel direct = model.compile(ModelCompileLevel::Direct);
            std::ostringstream direct_stream, basic_stream;
            direct.render(direct_stream, *direct.root());
            basic.render(basic_stream, *basic.root());
            return basic_stream.str() == direct_stream.str();
        }

    public:
        BasicOverlappingGrids() : Test::Base("Model::Compile::Optional::Liveness::OverlappingGrids") {}
        bool
        run() override {
            Gecode::Model repeated;
            auto values = repeated.int_vars(64, 1, 1);
            const auto sparse = repeated.matrix(values, 8, 8).slice(2, 5, 1, 7);
            for (unsigned int i = 0; i < 256; i++)
                output(repeated, sparse);
            branch(repeated, {values[13]}, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel basic = repeated.compile();
            if (basic.int_var_count() != values.size() || basic.output_segments().size() != 256 ||
                explicit_grid(basic, 0) || !renders_like_direct(repeated, basic))
                return false;

            Gecode::Model edges;
            auto edge_values = edges.int_vars(12, 2, 2);
            const auto matrix = edges.matrix(edge_values, 4, 3);
            output(edges, matrix.row(0));
            output(edges, matrix.column(3));
            output(edges, matrix.slice(0, 4, 2, 3));
            CompiledModel edge_basic = edges.compile();
            if (edge_basic.int_var_count() != edge_values.size() || explicit_grid(edge_basic, 0) ||
                !renders_like_direct(edges, edge_basic))
                return false;

            Gecode::Model overlap;
            auto overlap_values = overlap.int_vars(20, 1, 1);
            const auto overlap_matrix = overlap.matrix(overlap_values, 5, 4);
            output(overlap, overlap_matrix.slice(0, 3, 0, 4));
            output(overlap, overlap_matrix.slice(1, 4, 0, 4));
            branch(overlap, {overlap_values[4]}, INT_VAR_NONE(), INT_VAL_MIN());
            auto affine_values = overlap.int_vars(128, 1, 1);
            output(overlap, overlap.matrix(affine_values, 128, 1));
            auto late_values = overlap.int_vars(15, 1, 1);
            output(overlap, overlap.matrix(late_values, 5, 3).slice(0, 3, 0, 3));
            branch(overlap, {late_values[4]}, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel overlap_basic = overlap.compile();
            if (overlap_basic.int_var_count() != overlap_values.size() + affine_values.size() + late_values.size() ||
                explicit_grid(overlap_basic, 2) || !renders_like_direct(overlap, overlap_basic))
                return false;

            Gecode::Model empty;
            auto empty_values = empty.int_vars(12, 0, 1);
            output(empty, empty.matrix(empty_values, 4, 3).slice(0, 0, 0, 3));
            CompiledModel empty_basic = empty.compile();
            return empty_basic.int_var_count() == empty_values.size() && renders_like_direct(empty, empty_basic);
        }
    } basic_overlapping_grids;

    class BasicCustomBarrier : public Test::Base {
    public:
        BasicCustomBarrier() : Test::Base("Model::Compile::Optional::Cse::CustomBarrier") {}
        bool
        run() override {
            Gecode::Model model;
            IntRef x = model.int_var(0, 1);
            rel(model, x == 0);
            auto posts = std::make_shared<unsigned int>(0);
            post(model, "barrier", {}, ModelPropagatorCallback([posts](ModelPropagatorContext&) { ++*posts; }));
            rel(model, x == 0);
            ModelCompileOptions options;
            options.level = ModelCompileLevel::Direct;
            options.enable_passes = {"cse"};
            CompiledModel compiled = model.compile(options);
            if (compiled.report().common_operations != 0 || compiled.pass_names() != model_compile_pipeline(options) ||
                *posts != 0)
                return false;
            std::unique_ptr<ModelSpace> root = compiled.root();
            return *posts == 1 && root->status() != SS_FAILED && root->var(x).assigned() && root->var(x).val() == 0;
        }
    } basic_custom_barrier;

    class LiftedCumulative : public Test::Base {
        /// A model of three aligned rows, whose durations, demands and
        /// capacities are constants or fixed variables
        static Gecode::Model
        fixture(bool constants) {
            Gecode::Model m;
            auto s = m.int_vars(4, 0, 4);
            std::vector<IntRef> d;
            for (int x : {2, 2, 2, 2})
                d.push_back(m.int_var(x, x));
            const int rows[3][4] = {{3, 1, 2, 4}, {1, 3, 2, 4}, {2, 2, 1, 4}};
            for (const auto& values : rows) {
                if (constants) {
                    cumulative(m, 5, s, IntArgs({2, 2, 2, 2}), IntArgs(4, values), IPL_DOM);
                    continue;
                }
                std::vector<IntRef> u;
                for (int x : values)
                    u.push_back(m.int_var(x, x));
                auto capacity = m.int_var(5, 5);
                cumulative(m, capacity, {s[0], s[1], s[2], s[3]}, d, u, IPL_DOM);
            }
            branch(m, s, INT_VAR_NONE(), INT_VAL_MIN());
            return m;
        }
        /// A cumulative row with its durations, demands and capacity as values
        struct Row {
            ModelCumulativeKind kind;
            std::vector<std::uint32_t> starts;
            std::vector<int> durations, demands;
            int capacity;
            IntPropLevel ipl;
            bool operator==(const Row&) const = default;
        };
        /// Return the row of \a record, reading fixed variables as values;
        /// durations and demands stay empty unless both are variables or both
        /// are constants
        static Row
        row(const CompiledModel& compiled, const ModelDetail::CumulativeSchedulingRecord& r) {
            using Kind = ModelCumulativeKind;
            const auto& scheduling = *Inspector::store(compiled).scheduling;
            const std::uint32_t* variables = scheduling.cumulative_variables.data() + r.variable_first;
            const int* values = scheduling.cumulative_values.data() + r.value_first;
            const auto domains = compiled.int_domains();
            const std::size_t n = r.count;
            Row result{r.kind, {}, {}, {}, 0, static_cast<IntPropLevel>(r.ipl)};
            result.starts.assign(variables, variables + n);
            if (r.kind == Kind::Cumulative && !ModelDetail::has_task_types(r)) {
                for (std::size_t i = 0; i < n; i++) {
                    result.durations.push_back(domains[variables[n + i]].min);
                    result.demands.push_back(domains[variables[2 * n + i]].min);
                }
            } else if ((r.kind == Kind::FixedCumulative || r.kind == Kind::OptionalCumulative) &&
                       !ModelDetail::has_explicit_ends(r) && !ModelDetail::has_task_types(r)) {
                result.durations.assign(values, values + n);
                result.demands.assign(values + n, values + 2 * n);
            }
            result.capacity =
                ModelDetail::has_capacity_variable(r) ? domains[r.capacity].min : static_cast<int>(r.capacity);
            return result;
        }
        /// A compile of a model and its cumulative rows before lowering
        struct Observed {
            CompiledModel compiled;
            std::vector<Row> rows;
        };
        static Observed
        observe(const Gecode::Model& model, ModelCompileLevel level) {
            Observed observed{model.compile(level), {}};
            if (!ModelDetail::Access::store(observed.compiled))
                return observed;
            const auto& store = Inspector::store(observed.compiled);
            for (std::uint32_t i :
                 ModelSupport::operation_records(store, ModelDetail::OperationKind::CumulativeScheduling))
                observed.rows.push_back(row(observed.compiled, store.scheduling->cumulative_records[i]));
            return observed;
        }
        static bool
        valid_rows(const Observed& observed, bool& unit, bool& non_unit) {
            const auto& rows = observed.rows;
            std::vector<Row> source;
            unit = false;
            non_unit = false;
            for (const auto& r : rows)
                if (r.kind == ModelCumulativeKind::Cumulative)
                    source.push_back(r);
            if (source.empty())
                return false;
            for (const auto& r : rows)
                if (r.kind == ModelCumulativeKind::FixedCumulative) {
                    if (r.ipl != IPL_DOM || r.starts != source.front().starts ||
                        r.durations != source.front().durations)
                        return false;
                    for (int a : r.demands) {
                        unit |= a == 1;
                        non_unit |= a > 1;
                    }
                    const std::size_t assignments = static_cast<std::size_t>(1) << r.demands.size();
                    for (std::size_t mask = 0; mask < assignments; mask++) {
                        bool feasible = true;
                        for (const auto& q : source) {
                            int used = 0;
                            for (std::size_t i = 0; i < q.demands.size(); i++)
                                if (mask & (static_cast<std::size_t>(1) << i))
                                    used += q.demands[i];
                            feasible &= used <= q.capacity;
                        }
                        if (!feasible)
                            continue;
                        int used = 0;
                        for (std::size_t i = 0; i < r.demands.size(); i++)
                            if (mask & (static_cast<std::size_t>(1) << i))
                                used += r.demands[i];
                        if (used > r.capacity)
                            return false;
                    }
                }
            return source.size() == 3 &&
                   rows.size() == source.size() + diagnostics(observed.compiled).lifted_cumulative_constraints;
        }

    public:
        LiftedCumulative() : Test::Base("Model::Compile::Optional::LiftedCumulative") {}
        bool
        run() override {
            auto m = fixture(false);
            auto o2 = m.compile(ModelCompileLevel::Advanced);
            const auto observed = observe(m, ModelCompileLevel::Full);
            const auto& o3 = observed.compiled;
            ModelCompileOptions disabled;
            disabled.level = ModelCompileLevel::Full;
            disabled.disable_passes = {"lifted-cumulative"};
            auto off = m.compile(disabled);
            ModelCompileOptions enabled;
            enabled.level = ModelCompileLevel::Basic;
            enabled.enable_passes = {"lifted-cumulative"};
            auto on = m.compile(enabled);
            bool unit = false, non_unit = false;
            if (!check(valid_rows(observed, unit, non_unit) && unit && non_unit,
                       "the lifted rows are implied by the source rows and mix unit and larger demands"))
                return false;
            if (diagnostics(o2).lifted_cumulative_constraints != 0 || diagnostics(o3).lifted_cumulative_groups == 0 ||
                diagnostics(o3).lifted_cumulative_covers == 0 || diagnostics(o3).lifted_cumulative_constraints == 0 ||
                diagnostics(off).lifted_cumulative_constraints != 0 ||
                diagnostics(on).lifted_cumulative_constraints == 0)
                return false;
            const auto constants = fixture(true).compile(ModelCompileLevel::Full);
            if (!check(diagnostics(constants).lifted_cumulative_constraints ==
                               diagnostics(o3).lifted_cumulative_constraints &&
                           solution_set(constants) == solution_set(off),
                       "constant arguments give the same lifted rows"))
                return false;
            Gecode::Model unsupported;
            auto s = unsupported.int_vars(2, 0, 2);
            auto variable_duration = unsupported.int_var(1, 2);
            auto one = unsupported.int_var(1, 1), zero = unsupported.int_var(0, 0);
            auto capacity = unsupported.int_var(1, 1);
            cumulative(unsupported, capacity, {s[0], s[1]}, {variable_duration, one}, {one, zero});
            cumulative(unsupported, capacity, {s[0], s[1]}, {variable_duration, one}, {zero, one});
            if (diagnostics(unsupported.compile(ModelCompileLevel::Full)).lifted_cumulative_constraints != 0)
                return false;
            return check(solution_set(o3) == solution_set(off) && solution_set(on) == solution_set(o2),
                         "lifting keeps the solutions on the starts") &&
                   m.operation_count() == 4;
        }
    } lifted_cumulative;

}} // namespace Test::Model

// STATISTICS: test-model-compile
