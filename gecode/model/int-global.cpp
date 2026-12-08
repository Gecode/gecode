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
#include <algorithm>
#include <gecode/model/flatzinc.hh>
#include <gecode/model/posting-internal.hpp>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    void
    distinct(Model& model, const Model::IntExprArgs& expressions, IntPropLevel ipl) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "distinct(Model)");
        validate_propagation_level(ipl, "distinct(Model)");
        const std::size_t count = static_cast<std::size_t>(expressions.size());
        Region region;
        ModelDetail::DistinctTerm* staged = region.alloc<ModelDetail::DistinctTerm>(static_cast<unsigned long>(count));
        std::uint32_t* seen = region.alloc<std::uint32_t>(static_cast<unsigned long>(count));
        std::size_t staged_count = 0;
        for (const Model::IntExpr& expression : expressions) {
            if (!Access::valid(expression) || Access::size(expression) != 1 || Access::term(expression, 0).boolean ||
                Access::term(expression, 0).coefficient != 1)
                throw ModelInvalidArgument("distinct(Model): expected x + constant expressions");
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, Access::term(expression, 0).id,
                                                                       "distinct(Model)");
            if (Access::constant(expression) < Int::Limits::min || Access::constant(expression) > Int::Limits::max)
                throw ModelLimitExceeded("distinct(Model): offset outside Gecode limits");
            const std::uint32_t variable = ModelDetail::handle_index(Access::term(expression, 0).id);
            seen[staged_count] = variable;
            const ModelDetail::IntDomain& domain = s.int_domains[variable];
            const std::int64_t shifted_min = static_cast<std::int64_t>(domain.min) + Access::constant(expression);
            const std::int64_t shifted_max = static_cast<std::int64_t>(domain.max) + Access::constant(expression);
            if ((shifted_min < Int::Limits::min) || (shifted_max > Int::Limits::max))
                throw Int::OutOfLimits("distinct(Model)");
            staged[staged_count++] = {variable, static_cast<int>(Access::constant(expression))};
        }
        std::sort(seen, seen + count);
        if (std::adjacent_find(seen, seen + count) != seen + count)
            throw Int::ArgumentSame("distinct(Model)");
        ModelDetail::StoreEdit edit(s, "distinct(Model)");
        const std::uint32_t first = edit.reserve(s.distinct_terms, count);
        s.distinct_terms.append(staged, staged + count);
        const std::uint32_t record = edit.reserve(s.distincts, 1);
        s.distincts.push_back({first, static_cast<std::uint32_t>(count), static_cast<unsigned char>(ipl), 0});
        (void)edit.append_operation(ModelDetail::OperationKind::Distinct, record);
        edit.commit();
    }

    namespace {
        bool
        has_repeated_variable(std::span<const IntRef> x) {
            const std::size_t n = x.size();
            Region region;
            std::uint64_t* ids = region.alloc<std::uint64_t>(static_cast<unsigned long>(n));
            for (std::size_t i = 0; i < n; i++)
                ids[i] = x[i].id();
            std::sort(ids, ids + n);
            return std::adjacent_find(ids, ids + n) != ids + n;
        }

        /// Whether \a kind keeps values in the exceptions pool. The auxiliary
        /// span of the other kinds starts at their presences.
        bool
        has_values(ModelDetail::IntGlobalKind kind) {
            using ModelDetail::IntGlobalKind;
            return kind != IntGlobalKind::DistinctOptional && kind != IntGlobalKind::NValue &&
                   kind != IntGlobalKind::AllEqual && kind != IntGlobalKind::NotAllEqual;
        }

        /**
         * Append, within \a edit, \a kind over the variables \a x, with
         * optional \a presences, the values \a data, and for NValue the
         * variable \a result. DistinctOptional keeps its presences as its
         * auxiliary span, and other kinds with presences store the first
         * presence plus one as their result.
         */
        template <class Ref>
        void
        append_int_global(ModelDetail::StoreEdit& edit, ModelDetail::Store& s, ModelDetail::IntGlobalKind kind,
                          std::span<const Ref> x, std::span<const BoolRef> presences, std::span<const int> data,
                          std::uint32_t result, IntPropLevel p) {
            auto& globals = edit.family(s.globals).int_globals;
            const std::uint32_t variable_first = edit.reserve(globals.variables, x.size());
            append_indexes(globals.variables, x);
            const std::uint32_t presence_first = edit.reserve(globals.presences, presences.size());
            append_indexes(globals.presences, presences);
            const std::uint32_t data_first = edit.reserve(globals.exceptions, data.size());
            globals.exceptions.append(data.begin(), data.end());
            const bool values = has_values(kind);
            std::uint32_t result_field = kind == ModelDetail::IntGlobalKind::NValue ? result : 0;
            if (values && !presences.empty())
                result_field = presence_first + 1;
            const std::uint32_t record = edit.reserve(globals.records, 1);
            globals.records.push_back({variable_first,
                                       values ? data_first : presence_first,
                                       static_cast<std::uint32_t>(x.size()),
                                       static_cast<std::uint32_t>(values ? data.size() : presences.size()),
                                       result_field,
                                       kind,
                                       static_cast<unsigned char>(p),
                                       {0, 0}});
            (void)edit.append_operation(ModelDetail::OperationKind::IntGlobal, record);
        }

        /// Record \a kind over the variables \a x of \a Family, as
        /// append_int_global describes.
        template <class Family, class Ref>
        void
        write_int_global(std::unique_ptr<ModelDetail::Store>& model_store, ModelDetail::IntGlobalKind kind,
                         std::span<const Ref> x, std::span<const BoolRef> presences, std::span<const int> data,
                         IntRef result, IntPropLevel p, const char* where) {
            using ModelDetail::IntGlobalKind;
            ModelDetail::Store& s = ModelDetail::construction_store(model_store, where);
            validate_propagation_level(p, where);
            for (Ref v : x)
                ModelDetail::construction_validate<Family>(s, v.id(), where);
            for (BoolRef v : presences)
                ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, v.id(), where);
            if (kind == IntGlobalKind::NValue)
                ModelDetail::construction_validate<ModelDetail::IntFamily>(s, result.id(), where);
            if (!presences.empty() && presences.size() != x.size())
                throw Int::ArgumentSizeMismatch(where);
            // Excepted values need not be possible variable values.
            if (kind != IntGlobalKind::DistinctExcept)
                for (int v : data)
                    Int::Limits::check(v, where);
            ModelDetail::StoreEdit edit(s, where);
            append_int_global(edit, s, kind, x, presences, data,
                              kind == IntGlobalKind::NValue ? ModelDetail::handle_index(result.id()) : 0, p);
            edit.commit();
        }
        /// The values of \a set, checked against the integer limits.
        ModelDetail::Pool<int>
        set_values(const IntSet& set, const char* where) {
            ModelDetail::Pool<int> values;
            if (set.size() == 0)
                return values;
            // Check the bounds first, as iterating up to INT_MAX overflows.
            Int::Limits::check(set.min(), where);
            Int::Limits::check(set.max(), where);
            for (IntSetValues i(set); i(); ++i)
                values.push_back(i.val());
            return values;
        }
    } // namespace

    void
    ModelDetail::Posting::record_int_global(std::unique_ptr<ModelDetail::Store>& model_store,
                                            ModelDetail::IntGlobalKind kind, std::span<const IntRef> x,
                                            std::span<const BoolRef> presences, std::span<const int> data,
                                            IntRef result, IntPropLevel p, const char* location) {
        write_int_global<ModelDetail::IntFamily>(model_store, kind, x, presences, data, result, p, location);
    }

    void
    distinct(Model& m, const IntArgs& n, const Model::IntExprArgs& x, IntPropLevel p) {
        const char* where = "distinct(Model,offsets)";
        if (n.size() != x.size())
            throw Int::ArgumentSizeMismatch(where);
        Model::IntExprArgs shifted(x.size());
        for (int i = 0; i < x.size(); i++)
            shifted[i] = Model::IntExpr(ModelDetail::IntIdentity::require(x[i], where)) + n[i];
        distinct(m, shifted, p);
    }
    void
    distinct(Model& m, const Model::OptionalIntExprArgs& x, IntPropLevel p) {
        const char* where = "distinct(Model,optional)";
        const auto split = ModelDetail::parallel_presence(x, where);
        record_int_global(Access::store(m), ModelDetail::IntGlobalKind::DistinctOptional,
                          ModelDetail::view(split.values), ModelDetail::view(split.presences), {}, IntRef(), p, where);
    }
    void
    distinct(Model& m, const Model::IntExprArgs& variables, const IntSet& excepted, IntPropLevel p) {
        const char* where = "distinct(Model,excepted)";
        const auto x = ModelDetail::IntIdentity::extract(variables, where);
        // As in MiniZinc, a repeated variable must take an excepted value, so
        // only pairwise distinct variables without exceptions are a distinct.
        if (excepted.size() == 0 && !has_repeated_variable(ModelDetail::view(x))) {
            distinct(m, variables, p);
            return;
        }
        const auto values = set_values(excepted, where);
        record_int_global(Access::store(m), ModelDetail::IntGlobalKind::DistinctExcept, ModelDetail::view(x), {},
                          ModelDetail::view(values), IntRef(), p, where);
    }

    namespace {

        /**
         * Commit \a record over \a positions, with the requirement matrix
         * \a requirements and the metric \a metric when they are given. The
         * caller has checked every argument, so only the store edit can throw,
         * and a throw leaves the model unchanged.
         */
        void
        record_distance(ModelDetail::Store& s, ModelDetail::DistanceRecord record, std::span<const IntRef> positions,
                        const IntArgs* requirements, const IntDistance* metric, const char* where) {
            ModelDetail::StoreEdit edit(s, where);
            auto& distances = edit.family(s.globals).distances;
            record.first = edit.reserve(distances.variables, positions.size());
            append_indexes(distances.variables, positions);
            if (requirements) {
                record.requirement_first =
                    edit.reserve(distances.requirements, static_cast<std::size_t>(requirements->size()));
                distances.requirements.append(requirements->begin(), requirements->end());
            }
            if (metric) {
                record.metric = edit.reserve(distances.metrics, 1);
                distances.metrics.push_back(*metric);
            }
            const std::uint32_t index = edit.reserve(distances.records, 1);
            distances.records.push_back(record);
            (void)edit.append_operation(ModelDetail::OperationKind::Distance, index);
            edit.commit();
        }

        /// Check \a count positions and \a kind as native minimum_distance does.
        void
        check_minimum_distance(std::size_t count, MinDistancePropKind kind, const char* where) {
            if (count < 2)
                throw Int::TooFewArguments(where);
            if (kind != MDP_DECOMPOSED && kind != MDP_SINGLE)
                throw Int::IllegalOperation(where);
            const long long n = static_cast<long long>(count);
            Int::Limits::nonnegative(n * (n - 1) / 2, where);
        }

        /**
         * Check that \a r is the row-major, symmetric, nonnegative \a count by
         * \a count requirement matrix with a zero diagonal, as native
         * minimum_distance does.
         */
        void
        check_requirements(std::size_t count, const IntArgs& r, const char* where) {
            const int n = static_cast<int>(count);
            if (static_cast<long long>(n) * n != r.size())
                throw Int::ArgumentSizeMismatch(where);
            for (int i = 0; i < n; i++)
                for (int j = 0; j < n; j++) {
                    Int::Limits::nonnegative(r[i * n + j], where);
                    if ((i == j && r[i * n + j] != 0) || r[i * n + j] != r[j * n + i])
                        throw Int::IllegalOperation(where);
                }
        }

        /// Record minimum_distance, with the requirements \a r when given.
        void
        record_minimum_distance(Model& model, const Model::IntExprArgs& x, const Model::IntExpr& z,
                                const IntDistance& d, const IntArgs* r, IntPropLevel ipl, MinDistancePropKind kind,
                                const char* where) {
            const auto positions = ModelDetail::IntIdentity::extract(x, where);
            const IntRef result = ModelDetail::IntIdentity::extract(z, where);
            ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
            validate_propagation_level(ipl, where);
            for (IntRef position : positions)
                validate_int(s, position.id(), where);
            validate_int(s, result.id(), where);
            check_minimum_distance(positions.size(), kind, where);
            if (r)
                check_requirements(positions.size(), *r, where);
            const ModelDetail::DistanceRecord record = {
                0,
                static_cast<std::uint32_t>(positions.size()),
                ModelDetail::handle_index(result.id()),
                0,
                0,
                ModelDistanceOpcode::MinimumDistance,
                static_cast<unsigned char>(r ? ModelDetail::DistanceFlag::requirements : 0),
                static_cast<unsigned char>(ipl),
                static_cast<unsigned char>(kind)};
            record_distance(s, record, ModelDetail::view(positions), r, &d, where);
        }

    } // namespace

    void
    inter_distance(Model& model, const Model::IntExprArgs& x, const Model::IntExpr& p, IntPropLevel ipl) {
        const char* where = "inter_distance(Model)";
        const auto positions = ModelDetail::IntIdentity::extract(x, where);
        const ModelDetail::IntOperand separation = ModelDetail::IntIdentity::operand(p, where);
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
        validate_propagation_level(ipl, where);
        for (IntRef position : positions)
            validate_int(s, position.id(), where);
        if (!separation.constant)
            validate_int(s, separation.id, where);
        if (positions.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded(std::string(where) + ": too many arguments");
        // A negative constant is kept: lowering fails it.
        const ModelDetail::DistanceRecord record = {
            0,
            static_cast<std::uint32_t>(positions.size()),
            separation.constant ? static_cast<std::uint32_t>(separation.value)
                                : ModelDetail::handle_index(separation.id),
            0,
            0,
            ModelDistanceOpcode::InterDistance,
            static_cast<unsigned char>(separation.constant ? ModelDetail::DistanceFlag::constant_separation : 0),
            static_cast<unsigned char>(ipl),
            0};
        record_distance(s, record, ModelDetail::view(positions), nullptr, nullptr, where);
    }

    void
    minimum_distance(Model& model, const Model::IntExprArgs& x, const Model::IntExpr& z, const IntDistance& d,
                     IntPropLevel ipl, MinDistancePropKind kind) {
        record_minimum_distance(model, x, z, d, nullptr, ipl, kind, "minimum_distance(Model)");
    }

    void
    minimum_distance(Model& model, const Model::IntExprArgs& x, const Model::IntExpr& z, const IntDistance& d,
                     const IntArgs& r, IntPropLevel ipl, MinDistancePropKind kind) {
        record_minimum_distance(model, x, z, d, &r, ipl, kind, "minimum_distance(Model,requirements)");
    }

    void
    nvalues(Model& m, const Model::IntExprArgs& x, IntRelType relation, Model::IntExpr y, IntPropLevel p) {
        const char* where = "nvalues(Model)";
        const auto variables = ModelDetail::IntIdentity::require(x, where);
        const IntRef result = ModelDetail::IntIdentity::require(std::move(y), where);
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(m), where);
        // Check every operand before the comparison adds its auxiliary.
        for (IntRef variable : variables)
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, variable.id(), where);
        ModelDetail::construction_validate<ModelDetail::IntFamily>(s, result.id(), where);
        validate_relation(relation, where);
        validate_propagation_level(p, where);
        if (relation == IRT_EQ) {
            record_int_global(Access::store(m), ModelDetail::IntGlobalKind::NValue, ModelDetail::view(variables), {},
                              {}, result, p, where);
            return;
        }
        // The store records the number of values exactly in an auxiliary;
        // other relations compare that number with y, all in one edit.
        Int::Limits::check(static_cast<long long>(variables.size()), where);
        ModelDetail::StoreEdit edit(s, where);
        const std::uint32_t number = edit.append_variables(
            s.int_domains, s.int_retained, 1, ModelDetail::IntDomain{0, static_cast<int>(variables.size())}, false);
        append_int_global(edit, s, ModelDetail::IntGlobalKind::NValue, ModelDetail::view(variables), {}, {}, number, p);
        const std::uint32_t first = edit.reserve(s.linear_terms, 2);
        s.linear_terms.push_back({ModelDetail::handle_index(result.id()), -1});
        s.linear_terms.push_back({number, 1});
        const std::uint32_t linear = edit.reserve(s.linears, 1);
        s.linears.push_back({first, 2, static_cast<unsigned char>(relation), static_cast<unsigned char>(p), 0});
        (void)edit.append_operation(ModelDetail::OperationKind::Linear, linear);
        edit.commit();
    }

    namespace {
        /// Record a count global from \a record and its operand spans.
        void
        record_count_global(Model& m, ModelDetail::CountGlobalRecord record, std::span<const IntRef> x,
                            std::span<const IntRef> auxiliary, std::span<const BoolRef> presences,
                            std::span<const int> values, std::span<const int> bounds, const char* where,
                            const IntSetArgs* sets = nullptr) {
            auto& s = ModelDetail::construction_store(Access::store(m), where);
            for (auto v : x)
                ModelDetail::construction_validate<ModelDetail::IntFamily>(s, v.id(), where);
            for (auto v : auxiliary)
                ModelDetail::construction_validate<ModelDetail::IntFamily>(s, v.id(), where);
            if (!presences.empty() && presences.size() != x.size())
                throw Int::ArgumentSizeMismatch(where);
            for (auto v : presences)
                ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, v.id(), where);
            ModelDetail::StoreEdit edit(s, where);
            auto& globals = edit.family(s.globals).count_globals;
            const std::uint32_t variable_first = edit.reserve(globals.variables, x.size());
            append_indexes(globals.variables, x);
            const std::uint32_t presence_first = edit.reserve(globals.presences, presences.size());
            append_indexes(globals.presences, presences);
            const std::uint32_t auxiliary_first = edit.reserve(globals.auxiliaries, auxiliary.size());
            append_indexes(globals.auxiliaries, auxiliary);
            const std::uint32_t value_first = edit.reserve(globals.values, values.size());
            globals.values.append(values.begin(), values.end());
            const std::uint32_t bound_first = edit.reserve(globals.bounds, bounds.size());
            globals.bounds.append(bounds.begin(), bounds.end());
            const std::uint32_t set_first =
                edit.reserve(globals.sets, sets ? static_cast<std::size_t>(sets->size()) : 0);
            if (sets)
                for (const IntSet& set : *sets)
                    globals.sets.push_back(set);
            record.variable_first = variable_first;
            record.variable_count = static_cast<std::uint32_t>(x.size());
            record.presence_first = presence_first;
            // A reified count stores its control here, not a pool offset.
            if (record.kind != ModelDetail::CountGlobalKind::Count ||
                !(record.flags & ModelDetail::CountGlobalFlag::reified))
                record.auxiliary_first = record.kind == ModelDetail::CountGlobalKind::Gcc       ? auxiliary_first
                                         : record.kind == ModelDetail::CountGlobalKind::GccSets ? set_first
                                                                                                : value_first;
            record.auxiliary_count =
                static_cast<std::uint32_t>(record.kind == ModelDetail::CountGlobalKind::Gcc       ? auxiliary.size()
                                           : record.kind == ModelDetail::CountGlobalKind::GccSets ? sets->size()
                                                                                                  : values.size());
            if (record.kind == ModelDetail::CountGlobalKind::GccBounds)
                record.value = bound_first;
            if (record.kind == ModelDetail::CountGlobalKind::GccSets)
                record.value = value_first;
            if (record.kind == ModelDetail::CountGlobalKind::Gcc)
                record.result = value_first;
            const std::uint32_t index = edit.reserve(globals.records, 1);
            globals.records.push_back(record);
            (void)edit.append_operation(ModelDetail::OperationKind::CountGlobal, index);
            edit.commit();
        }

        /// The count record field for \a operand, validated in \a s.
        std::uint32_t
        count_operand(const ModelDetail::Store& s, const ModelDetail::IntOperand& operand, const char* where) {
            if (operand.constant)
                return static_cast<std::uint32_t>(operand.value);
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, operand.id, where);
            return ModelDetail::handle_index(operand.id);
        }
        /// The count flags marking a constant value and a constant result.
        unsigned char
        count_constants(const ModelDetail::IntOperand& value, const ModelDetail::IntOperand& result) {
            return static_cast<unsigned char>((value.constant ? ModelDetail::CountGlobalFlag::constant_value : 0U) |
                                              (result.constant ? ModelDetail::CountGlobalFlag::constant_result : 0U));
        }
    } // namespace
    void
    count(Model& m, const Model::IntExprArgs& x, const Model::IntExpr& v, IntRelType r, const Model::IntExpr& n,
          IntPropLevel p) {
        const char* where = "count(Model)";
        const auto variables = ModelDetail::IntIdentity::extract(x, where);
        const auto value = ModelDetail::IntIdentity::operand(v, where);
        const auto result = ModelDetail::IntIdentity::operand(n, where);
        auto& s = ModelDetail::construction_store(Access::store(m), where);
        const std::uint32_t value_field = count_operand(s, value, where);
        const std::uint32_t result_field = count_operand(s, result, where);
        validate_relation(r, where);
        validate_propagation_level(p, where);
        record_count_global(m,
                            {0, 0, 0, 0, 0, value_field, result_field, ModelDetail::CountGlobalKind::Count,
                             static_cast<unsigned char>(r), count_constants(value, result),
                             static_cast<unsigned char>(p)},
                            ModelDetail::view(variables), {}, {}, {}, {}, where);
    }
    void
    count(Model& m, const Model::IntExprArgs& x, const Model::IntExpr& v, IntRelType r, const Model::IntExpr& n,
          Model::Reify q, IntPropLevel p) {
        const char* where = "count(Model,reified)";
        const auto variables = ModelDetail::IntIdentity::extract(x, where);
        const auto value = ModelDetail::IntIdentity::operand(v, where);
        const auto result = ModelDetail::IntIdentity::operand(n, where);
        auto& s = ModelDetail::construction_store(Access::store(m), where);
        const std::uint32_t value_field = count_operand(s, value, where);
        const std::uint32_t result_field = count_operand(s, result, where);
        ModelDetail::ReificationValidator::validate(s, q, where);
        validate_relation(r, where);
        validate_propagation_level(p, where);
        const std::uint32_t control = Access::literal(q) ? 0U : ModelDetail::handle_index(Access::control(q));
        const unsigned char flags =
            static_cast<unsigned char>(count_constants(value, result) | ModelDetail::CountGlobalFlag::reified |
                                       (Access::mode(q) << ModelDetail::CountGlobalFlag::reification_mode_shift) |
                                       (Access::literal(q) << ModelDetail::CountGlobalFlag::reification_literal_shift));
        record_count_global(m,
                            {0, 0, 0, control, 0, value_field, result_field, ModelDetail::CountGlobalKind::Count,
                             static_cast<unsigned char>(r), flags, static_cast<unsigned char>(p)},
                            ModelDetail::view(variables), {}, {}, {}, {}, where);
    }
    void
    count(Model& m, const Model::IntExprArgs& x, const IntSet& set, IntRelType r, const Model::IntExpr& n,
          IntPropLevel p) {
        const char* where = "count(Model,set)";
        const auto variables = ModelDetail::IntIdentity::extract(x, where);
        const auto result = ModelDetail::IntIdentity::operand(n, where);
        auto& s = ModelDetail::construction_store(Access::store(m), where);
        const std::uint32_t result_field = count_operand(s, result, where);
        const auto values = set_values(set, where);
        validate_relation(r, where);
        validate_propagation_level(p, where);
        // Among has no value operand, so its value is always marked constant.
        const unsigned char flags =
            static_cast<unsigned char>(ModelDetail::CountGlobalFlag::constant_value |
                                       (result.constant ? ModelDetail::CountGlobalFlag::constant_result : 0U));
        record_count_global(m,
                            {0, 0, 0, 0, 0, 0, result_field, ModelDetail::CountGlobalKind::Among,
                             static_cast<unsigned char>(r), flags, static_cast<unsigned char>(p)},
                            ModelDetail::view(variables), {}, {}, ModelDetail::view(values), {}, where);
    }
    void
    count(Model& m, const Model::IntExprArgs& x, const IntArgs& y, IntRelType r, const Model::IntExpr& n,
          IntPropLevel p) {
        const char* where = "count(Model,matches)";
        const auto variables = ModelDetail::IntIdentity::extract(x, where);
        if (static_cast<std::size_t>(y.size()) != variables.size())
            throw Int::ArgumentSizeMismatch(where);
        const auto result = ModelDetail::IntIdentity::operand(n, where);
        auto& s = ModelDetail::construction_store(Access::store(m), where);
        const std::uint32_t result_field = count_operand(s, result, where);
        validate_relation(r, where);
        validate_propagation_level(p, where);
        // As for Among, there is no value operand, so the value is marked constant.
        const unsigned char flags =
            static_cast<unsigned char>(ModelDetail::CountGlobalFlag::constant_value |
                                       (result.constant ? ModelDetail::CountGlobalFlag::constant_result : 0U));
        record_count_global(m,
                            {0, 0, 0, 0, 0, 0, result_field, ModelDetail::CountGlobalKind::CountMatches,
                             static_cast<unsigned char>(r), flags, static_cast<unsigned char>(p)},
                            ModelDetail::view(variables), {}, {},
                            std::span<const int>(y.size() ? &y[0] : nullptr, static_cast<std::size_t>(y.size())), {},
                            where);
    }
    namespace {
        /// The flags of every global cardinality record, whose values are constant.
        constexpr unsigned int cardinality_base_flags =
            ModelDetail::CountGlobalFlag::constant_value | ModelDetail::CountGlobalFlag::constant_result;
        /// The flags of a global cardinality over optional variables.
        constexpr unsigned int optional_cardinality_flags =
            cardinality_base_flags | ModelDetail::CountGlobalFlag::optional;

        /// A view of the integers in \a values.
        std::span<const int>
        int_view(const IntArgs& values) {
            const std::size_t n = static_cast<std::size_t>(values.size());
            return std::span<const int>(n ? &values[0] : nullptr, n);
        }

        /// The flags of an open cardinality record, optional with \a presences.
        unsigned char
        open_cardinality_flags(std::span<const BoolRef> presences) {
            return static_cast<unsigned char>(presences.empty() ? cardinality_base_flags : optional_cardinality_flags);
        }

        /// Throw unless \a cover is strictly increasing within the limits.
        void
        check_open_cover(const IntArgs& cover, const char* where) {
            for (int i = 0; i < cover.size(); i++) {
                Int::Limits::check(cover[i], where);
                if (i && cover[i - 1] >= cover[i])
                    throw Int::ArgumentSame(where);
            }
        }

        /// Record that cover[i] occurs cardinalities[i] times in \a x, present
        /// as \a presences when they are given, leaving other values free.
        void
        record_open_cardinalities(Model& m, std::span<const IntRef> x, std::span<const BoolRef> presences,
                                  const IntArgs& cover, const Model::IntExprArgs& cardinalities, IntPropLevel p,
                                  const char* where) {
            const auto counts = ModelDetail::IntIdentity::extract(cardinalities, where);
            if (cover.size() != static_cast<int>(counts.size()))
                throw Int::ArgumentSizeMismatch(where);
            check_open_cover(cover, where);
            validate_propagation_level(p, where);
            record_count_global(m,
                                {0, 0, 0, 0, 0, 0, 0, ModelDetail::CountGlobalKind::Gcc, 0,
                                 open_cardinality_flags(presences), static_cast<unsigned char>(p)},
                                x, ModelDetail::view(counts), presences, int_view(cover), {}, where);
        }
        /// Record that cover[i] occurs low[i] to up[i] times in \a x, present
        /// as \a presences when they are given, leaving other values free.
        void
        record_open_cardinalities(Model& m, std::span<const IntRef> x, std::span<const BoolRef> presences,
                                  const IntArgs& cover, const IntArgs& low, const IntArgs& up, IntPropLevel p,
                                  const char* where) {
            if (cover.size() != low.size() || cover.size() != up.size())
                throw Int::ArgumentSizeMismatch(where);
            if (cover.size() > std::numeric_limits<int>::max() / 2)
                throw ModelLimitExceeded(std::string(where) + ": cover too large");
            check_open_cover(cover, where);
            IntArgs bounds(2 * cover.size());
            for (int i = 0; i < cover.size(); i++) {
                Int::Limits::check(low[i], where);
                Int::Limits::check(up[i], where);
                if (low[i] > up[i])
                    throw ModelInvalidArgument(std::string(where) + ": occurrence lower bound exceeds upper bound");
                bounds[2 * i] = low[i];
                bounds[2 * i + 1] = up[i];
            }
            validate_propagation_level(p, where);
            record_count_global(m,
                                {0, 0, 0, 0, static_cast<std::uint32_t>(cover.size()),
                                 static_cast<std::uint32_t>(bounds.size()), 0, ModelDetail::CountGlobalKind::GccBounds,
                                 0, open_cardinality_flags(presences), static_cast<unsigned char>(p)},
                                x, {}, presences, int_view(cover), int_view(bounds), where);
        }
    } // namespace

    void
    count(Model& m, const Model::OptionalIntExprArgs& ox, const Model::IntExpr& value, IntRelType r,
          const Model::IntExpr& result, IntPropLevel p) {
        const char* where = "count(Model,optional)";
        const IntRef v = ModelDetail::IntIdentity::extract(value, where);
        const IntRef n = ModelDetail::IntIdentity::extract(result, where);
        const auto split = ModelDetail::parallel_presence(ox, where);
        auto& s = ModelDetail::construction_store(Access::store(m), where);
        ModelDetail::construction_validate<ModelDetail::IntFamily>(s, v.id(), where);
        ModelDetail::construction_validate<ModelDetail::IntFamily>(s, n.id(), where);
        validate_relation(r, where);
        validate_propagation_level(p, where);
        record_count_global(m,
                            {0, 0, 0, 0, 0, ModelDetail::handle_index(v.id()), ModelDetail::handle_index(n.id()),
                             ModelDetail::CountGlobalKind::Count, static_cast<unsigned char>(r),
                             ModelDetail::CountGlobalFlag::optional, static_cast<unsigned char>(p)},
                            ModelDetail::view(split.values), {}, ModelDetail::view(split.presences), {}, {}, where);
    }
    void
    count(Model& m, const Model::OptionalIntExprArgs& ox, const IntSet& set, IntRelType r, const Model::IntExpr& result,
          IntPropLevel p) {
        const char* where = "count(Model,optional,set)";
        const IntRef n = ModelDetail::IntIdentity::extract(result, where);
        const auto split = ModelDetail::parallel_presence(ox, where);
        auto& s = ModelDetail::construction_store(Access::store(m), where);
        ModelDetail::construction_validate<ModelDetail::IntFamily>(s, n.id(), where);
        const auto values = set_values(set, where);
        validate_relation(r, where);
        validate_propagation_level(p, where);
        record_count_global(m,
                            {0, 0, 0, 0, 0, 0, ModelDetail::handle_index(n.id()), ModelDetail::CountGlobalKind::Among,
                             static_cast<unsigned char>(r),
                             static_cast<unsigned char>(ModelDetail::CountGlobalFlag::optional |
                                                        ModelDetail::CountGlobalFlag::constant_value),
                             static_cast<unsigned char>(p)},
                            ModelDetail::view(split.values), {}, ModelDetail::view(split.presences),
                            ModelDetail::view(values), {}, where);
    }

    namespace {
        /// Order cover positions by value, then by position.
        class CoverLess {
        public:
            explicit CoverLess(const IntArgs& values) : values(values) {}
            bool
            operator()(int i, int j) const {
                return values[i] < values[j] || (values[i] == values[j] && i < j);
            }

        private:
            const IntArgs& values;
        };

        /// The positions of \a values ordered by value, ties by position.
        IntArgs
        cover_order(const IntArgs& values) {
            IntArgs order = IntArgs::create(values.size(), 0);
            CoverLess less(values);
            if (order.size() > 0)
                Support::quicksort(&order[0], order.size(), less);
            return order;
        }

        /// Throw unless \a values has \a n entries within the integer limits.
        void
        check_cover(const IntArgs& values, std::size_t n, const char* where) {
            if (std::cmp_not_equal(values.size(), n))
                throw Int::ArgumentSizeMismatch(where);
            for (int value : values)
                Int::Limits::check(value, where);
        }

        /// The flags of a closed cardinality record, optional with \a presences.
        unsigned char
        closed_cardinality_flags(std::span<const BoolRef> presences) {
            return static_cast<unsigned char>(
                (presences.empty() ? cardinality_base_flags : optional_cardinality_flags) |
                ModelDetail::CountGlobalFlag::closed);
        }

        /**
         * Record native count of \a x, present as \a presences when they are
         * given, with cardinality variables \a c for the values \a v. The
         * cover is recorded sorted by value; a repeated value keeps each of its
         * cardinalities, which native count makes equal.
         */
        void
        record_cardinality_variables(Model& m, std::span<const IntRef> x, std::span<const BoolRef> presences,
                                     const Model::IntExprArgs& c, const IntArgs& v, IntPropLevel p, const char* where) {
            const auto counts = ModelDetail::IntIdentity::extract(c, where);
            check_cover(v, counts.size(), where);
            validate_propagation_level(p, where);
            const IntArgs order = cover_order(v);
            Region region;
            IntRef* sorted_counts = region.alloc<IntRef>(order.size());
            IntArgs cover(order.size());
            for (int i = 0; i < order.size(); i++) {
                sorted_counts[i] = counts[static_cast<std::size_t>(order[i])];
                cover[i] = v[order[i]];
            }
            const std::size_t n = static_cast<std::size_t>(cover.size());
            record_count_global(m,
                                {0, 0, 0, 0, 0, 0, 0, ModelDetail::CountGlobalKind::Gcc, 0,
                                 closed_cardinality_flags(presences), static_cast<unsigned char>(p)},
                                x, std::span<const IntRef>(sorted_counts, n), presences, int_view(cover), {}, where);
        }

        /**
         * Record native count of \a x, present as \a presences when they are
         * given, with cardinality sets \a c for the values \a v. The cover is
         * recorded sorted by value; native count intersects the sets of a
         * repeated value.
         */
        void
        record_cardinality_sets(Model& m, std::span<const IntRef> x, std::span<const BoolRef> presences,
                                const IntSetArgs& c, const IntArgs& v, IntPropLevel p, const char* where) {
            check_cover(v, static_cast<std::size_t>(c.size()), where);
            for (const IntSet& set : c) {
                Int::Limits::check(set.min(), where);
                Int::Limits::check(set.max(), where);
            }
            validate_propagation_level(p, where);
            const IntArgs order = cover_order(v);
            IntSetArgs sets(order.size());
            IntArgs cover(order.size());
            for (int i = 0; i < order.size(); i++) {
                sets[i] = c[order[i]];
                cover[i] = v[order[i]];
            }
            record_count_global(m,
                                {0, 0, 0, 0, 0, 0, 0, ModelDetail::CountGlobalKind::GccSets, 0,
                                 closed_cardinality_flags(presences), static_cast<unsigned char>(p)},
                                x, {}, presences, int_view(cover), {}, where, &sets);
        }
    } // namespace

    void
    count(Model& m, const Model::IntExprArgs& x, const Model::IntExprArgs& c, const IntArgs& v, IntPropLevel p) {
        const char* where = "count(Model,cardinalities)";
        const auto variables = ModelDetail::IntIdentity::extract(x, where);
        record_cardinality_variables(m, ModelDetail::view(variables), {}, c, v, p, where);
    }
    void
    count(Model& m, const Model::IntExprArgs& x, const IntSetArgs& c, const IntArgs& v, IntPropLevel p) {
        const char* where = "count(Model,cardinality sets)";
        const auto variables = ModelDetail::IntIdentity::extract(x, where);
        record_cardinality_sets(m, ModelDetail::view(variables), {}, c, v, p, where);
    }
    void
    count(Model& m, const Model::IntExprArgs& x, const IntSetArgs& c, IntPropLevel p) {
        const char* where = "count(Model,IntSetArgs)";
        const auto variables = ModelDetail::IntIdentity::extract(x, where);
        record_cardinality_sets(m, ModelDetail::view(variables), {}, c, IntArgs::create(c.size(), 0), p, where);
    }
    void
    count(Model& m, const Model::OptionalIntExprArgs& x, const Model::IntExprArgs& c, const IntArgs& v,
          IntPropLevel p) {
        const char* where = "count(Model,optional,cardinalities)";
        const auto split = ModelDetail::parallel_presence(x, where);
        record_cardinality_variables(m, ModelDetail::view(split.values), ModelDetail::view(split.presences), c, v, p,
                                     where);
    }
    void
    count(Model& m, const Model::OptionalIntExprArgs& x, const IntSetArgs& c, const IntArgs& v, IntPropLevel p) {
        const char* where = "count(Model,optional,cardinality sets)";
        const auto split = ModelDetail::parallel_presence(x, where);
        record_cardinality_sets(m, ModelDetail::view(split.values), ModelDetail::view(split.presences), c, v, p, where);
    }

    namespace {
        /// FlatZinc global cardinality posts bounds propagation by default.
        IntPropLevel
        flatzinc_cardinality_level(IntPropLevel p) {
            return p == IPL_DEF ? IPL_BND : p;
        }
    } // namespace

    void
    gecode_global_cardinality(Model& m, const Model::IntExprArgs& x, const IntArgs& cover,
                              const Model::IntExprArgs& counts, IntPropLevel p) {
        const char* where = "gecode_global_cardinality(Model)";
        const auto variables = ModelDetail::IntIdentity::extract(x, where);
        record_open_cardinalities(m, ModelDetail::view(variables), {}, cover, counts, flatzinc_cardinality_level(p),
                                  where);
    }
    void
    gecode_global_cardinality(Model& m, const Model::IntExprArgs& x, const IntArgs& cover, const IntArgs& low,
                              const IntArgs& up, IntPropLevel p) {
        const char* where = "gecode_global_cardinality(Model,bounds)";
        const auto variables = ModelDetail::IntIdentity::extract(x, where);
        record_open_cardinalities(m, ModelDetail::view(variables), {}, cover, low, up, flatzinc_cardinality_level(p),
                                  where);
    }
    void
    gecode_global_cardinality(Model& m, const Model::OptionalIntExprArgs& x, const IntArgs& cover,
                              const Model::IntExprArgs& counts, IntPropLevel p) {
        const char* where = "gecode_global_cardinality(Model,optional)";
        const auto split = ModelDetail::parallel_presence(x, where);
        record_open_cardinalities(m, ModelDetail::view(split.values), ModelDetail::view(split.presences), cover, counts,
                                  flatzinc_cardinality_level(p), where);
    }
    void
    gecode_global_cardinality(Model& m, const Model::OptionalIntExprArgs& x, const IntArgs& cover, const IntArgs& low,
                              const IntArgs& up, IntPropLevel p) {
        const char* where = "gecode_global_cardinality(Model,optional,bounds)";
        const auto split = ModelDetail::parallel_presence(x, where);
        record_open_cardinalities(m, ModelDetail::view(split.values), ModelDetail::view(split.presences), cover, low,
                                  up, flatzinc_cardinality_level(p), where);
    }

    namespace {
        /// The width, bounds and values of a sequence over \a count variables.
        ModelDetail::Pool<int>
        sequence_data(std::size_t count, const IntSet& set, int q, int l, int u, const char* where) {
            if (count == 0)
                throw Int::TooFewArguments(where);
            Int::Limits::check(q, where);
            Int::Limits::check(l, where);
            Int::Limits::check(u, where);
            if (q < 1 || std::cmp_greater(q, count))
                throw ModelInvalidArgument(std::string(where) + ": invalid window width");
            ModelDetail::Pool<int> data = {q, l, u};
            const auto values = set_values(set, where);
            data.append(values.begin(), values.end());
            return data;
        }
    } // namespace
    void
    sequence(Model& m, const Model::IntExprArgs& variables, const IntSet& set, int q, int l, int u, IntPropLevel p) {
        const char* where = "sequence(Model,int)";
        const auto x = ModelDetail::IntIdentity::extract(variables, where);
        record_int_global(Access::store(m), ModelDetail::IntGlobalKind::SequenceInt, ModelDetail::view(x), {},
                          ModelDetail::view(sequence_data(x.size(), set, q, l, u, where)), IntRef(), p, where);
    }
    void
    sequence(Model& m, const Model::BoolExprArgs& variables, const IntSet& set, int q, int l, int u, IntPropLevel p) {
        const char* where = "sequence(Model,bool)";
        const auto x = ModelDetail::BoolIdentity::extract(variables, where);
        write_int_global<ModelDetail::BoolFamily>(
            Access::store(m), ModelDetail::IntGlobalKind::SequenceBool, ModelDetail::view(x), {},
            ModelDetail::view(sequence_data(x.size(), set, q, l, u, where)), IntRef(), p, where);
    }
    void
    sequence(Model& m, const Model::OptionalIntExprArgs& x, const IntSet& set, int q, int l, int u, IntPropLevel p) {
        const char* where = "sequence(Model,optional)";
        const auto data = sequence_data(static_cast<std::size_t>(x.size()), set, q, l, u, where);
        const auto split = ModelDetail::parallel_presence(x, where);
        record_int_global(Access::store(m), ModelDetail::IntGlobalKind::SequenceInt, ModelDetail::view(split.values),
                          ModelDetail::view(split.presences), ModelDetail::view(data), IntRef(), p, where);
    }
    void
    precede(Model& m, const Model::IntExprArgs& x, int s, int t, IntPropLevel p) {
        const char* where = "precede(Model)";
        const int values[] = {s, t};
        record_int_global(Access::store(m), ModelDetail::IntGlobalKind::Precede,
                          ModelDetail::view(ModelDetail::IntIdentity::extract(x, where)), {},
                          std::span<const int>(values, 2), IntRef(), p, where);
    }
    void
    precede(Model& m, const Model::IntExprArgs& x, const IntArgs& c, IntPropLevel p) {
        const char* where = "precede(Model,chain)";
        record_int_global(Access::store(m), ModelDetail::IntGlobalKind::Precede,
                          ModelDetail::view(ModelDetail::IntIdentity::extract(x, where)), {},
                          std::span<const int>(c.begin(), static_cast<std::size_t>(c.size())), IntRef(), p, where);
    }
    void
    precede(Model& m, const Model::OptionalIntExprArgs& x, int s, int t, IntPropLevel p) {
        const char* where = "precede(Model,optional)";
        const auto split = ModelDetail::parallel_presence(x, where);
        const int values[] = {s, t};
        record_int_global(Access::store(m), ModelDetail::IntGlobalKind::PrecedeOptional,
                          ModelDetail::view(split.values), ModelDetail::view(split.presences),
                          std::span<const int>(values, 2), IntRef(), p, where);
    }
    void
    precede(Model& m, const Model::OptionalIntExprArgs& x, const IntArgs& c, IntPropLevel p) {
        if (c.size() < 2)
            return;
        const char* where = "precede(Model,optional)";
        const auto split = ModelDetail::parallel_presence(x, where);
        record_int_global(Access::store(m), ModelDetail::IntGlobalKind::PrecedeOptional,
                          ModelDetail::view(split.values), ModelDetail::view(split.presences),
                          std::span<const int>(c.begin(), static_cast<std::size_t>(c.size())), IntRef(), p, where);
    }
    void
    seq_precede_chain(Model& m, const Model::IntExprArgs& x, IntPropLevel p) {
        const char* where = "seq_precede_chain(Model)";
        record_int_global(Access::store(m), ModelDetail::IntGlobalKind::SeqPrecedeChain,
                          ModelDetail::view(ModelDetail::IntIdentity::extract(x, where)), {}, {}, IntRef(), p, where);
    }

} // namespace Gecode

// STATISTICS: model-any
