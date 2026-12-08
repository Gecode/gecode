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
#include <gecode/model/flatzinc.hh>
#include <gecode/model/posting-internal.hpp>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    namespace ModelDetail {
        struct SetRecorder;
    }

    namespace {
        /// Append the ranges of \a v to \a bounds and return the index of the first pair.
        std::uint32_t
        append_ranges(ModelDetail::Pool<int>& bounds, const IntSet& v) {
            const auto first = static_cast<std::uint32_t>(bounds.size());
            for (IntSetRanges q(v); q(); ++q) {
                bounds.push_back(q.min());
                bounds.push_back(q.max());
            }
            return first;
        }
    } // namespace

    struct ModelDetail::SetRecorder {
        static void
        record(Model& model, std::uint64_t left, std::uint64_t right, ModelDetail::SetOpcode opcode,
               unsigned char relation, const Model::Reify* reify, const char* where) {
            ModelDetail::Store& s = construction_store(Access::store(model), where);
            if (opcode == ModelDetail::SetOpcode::Relation || opcode == ModelDetail::SetOpcode::ConvexHull) {
                validate_set(s, left, where);
                validate_set(s, right, where);
            } else if (opcode == ModelDetail::SetOpcode::Member) {
                validate_int(s, left, where);
                validate_set(s, right, where);
            } else if (opcode == ModelDetail::SetOpcode::Domain) {
                validate_set(s, left, where);
            } else {
                validate_set(s, left, where);
                validate_int(s, right, where);
            }
            if (reify)
                ModelDetail::ReificationValidator::validate(s, *reify, where);
            ModelDetail::SetRecord r = {
                handle_index(left),
                handle_index(right),
                reify ? handle_index(Access::control(*reify)) : 0,
                0,
                opcode,
                relation,
                static_cast<unsigned char>(reify ? Access::mode(*reify) : std::to_underlying(RM_EQV)),
                static_cast<unsigned char>(IPL_DEF),
                reify ? ModelDetail::SetFlag::reified : static_cast<unsigned char>(0),
                static_cast<unsigned char>(reify ? Access::literal(*reify) : 0)};
            append_record(s, r, where);
        }
        /// Append the set record \a r with its operation in one edit of \a s.
        static void
        append_record(ModelDetail::Store& s, const ModelDetail::SetRecord& r, const char* where) {
            ModelDetail::StoreEdit edit(s, where);
            auto& records = edit.family(s.sets).records;
            const std::uint32_t record = edit.reserve(records, 1);
            records.push_back(r);
            (void)edit.append_operation(ModelDetail::OperationKind::Set, record);
            edit.commit();
        }
        static void
        domain(Model& model, SetRef set, SetRelType relation, const IntSet& domain, BoolRef result) {
            const char* where = "Model::compile";
            ModelDetail::Store& s = construction_store(Access::store(model), where);
            validate_set(s, set.id(), where);
            validate_bool(s, result.id(), where);
            Set::Limits::check(domain, where);
            const std::size_t ranges = domain.ranges();
            ModelDetail::StoreEdit edit(s, where);
            auto& sets = edit.family(s.sets);
            const std::uint32_t first = edit.reserve(sets.bounds, 2 * ranges);
            for (IntSetRanges range(domain); range(); ++range) {
                sets.bounds.push_back(range.min());
                sets.bounds.push_back(range.max());
            }
            const std::uint32_t record = edit.reserve(sets.records, 1);
            sets.records.push_back({handle_index(set.id()), first, handle_index(result.id()),
                                    static_cast<std::uint32_t>(ranges), ModelDetail::SetOpcode::Domain,
                                    static_cast<unsigned char>(relation), static_cast<unsigned char>(RM_EQV),
                                    static_cast<unsigned char>(IPL_DEF), ModelDetail::SetFlag::reified, 0});
            (void)edit.append_operation(ModelDetail::OperationKind::Set, record);
            edit.commit();
        }
        static void
        global(Model& m, ModelDetail::SetGlobalRecord r, std::span<const SetRef> sets, std::span<const IntRef> integers,
               std::span<const int> values, std::span<const int> bounds, const Model::Reify* q, const char* where) {
            ModelDetail::Store& s = construction_store(Access::store(m), where);
            for (const auto& x : sets)
                validate_set(s, x.id(), where);
            for (const auto& x : integers)
                validate_int(s, x.id(), where);
            if (q)
                ModelDetail::ReificationValidator::validate(s, *q, where);
            ModelDetail::StoreEdit edit(s, where);
            auto& globals = edit.family(s.sets).globals;
            r.set_first = edit.reserve(globals.sets, sets.size());
            r.set_count = static_cast<std::uint32_t>(sets.size());
            for (const auto& x : sets)
                globals.sets.push_back(handle_index(x.id()));
            r.int_first = edit.reserve(globals.integers, integers.size());
            r.int_count = static_cast<std::uint32_t>(integers.size());
            for (const auto& x : integers)
                globals.integers.push_back(handle_index(x.id()));
            r.value_first = edit.reserve(globals.values, values.size());
            r.value_count = static_cast<std::uint32_t>(values.size());
            globals.values.append(values.begin(), values.end());
            r.bound_first = edit.reserve(globals.bounds, bounds.size());
            r.bound_count = static_cast<std::uint32_t>(bounds.size());
            globals.bounds.append(bounds.begin(), bounds.end());
            r.control = q && !Access::literal(*q) ? handle_index(Access::control(*q)) : 0;
            r.mode = static_cast<unsigned char>(q ? Access::mode(*q) : std::to_underlying(RM_EQV));
            if (q) {
                namespace Flag = ModelDetail::SetGlobalFlag;
                const unsigned char literal = Access::literal(*q);
                r.flags = static_cast<unsigned char>(r.flags | Flag::reified | (literal ? Flag::control_literal : 0U) |
                                                     (literal << Flag::control_literal_value_shift));
            }
            const std::uint32_t record = edit.reserve(globals.records, 1);
            globals.records.push_back(r);
            (void)edit.append_operation(ModelDetail::OperationKind::SetGlobal, record);
            edit.commit();
        }
        static void
        algebra(Model& m, SetRef a, SetRef b, SetRef c, unsigned char op, const char* where) {
            ModelDetail::Store& s = construction_store(Access::store(m), where);
            validate_set(s, a.id(), where);
            validate_set(s, b.id(), where);
            validate_set(s, c.id(), where);
            append_record(s,
                          {handle_index(a.id()), handle_index(b.id()), handle_index(c.id()), 0,
                           ModelDetail::SetOpcode::Algebra, op, 0, static_cast<unsigned char>(IPL_DEF), 0, 0},
                          where);
        }
        static void
        ite(Model& m, BoolRef condition, SetRef then, SetRef otherwise, SetRef result, const char* where) {
            ModelDetail::Store& s = construction_store(Access::store(m), where);
            validate_bool(s, condition.id(), where);
            validate_set(s, then.id(), where);
            validate_set(s, otherwise.id(), where);
            validate_set(s, result.id(), where);
            append_record(s,
                          {handle_index(then.id()), handle_index(otherwise.id()), handle_index(result.id()),
                           handle_index(condition.id()), ModelDetail::SetOpcode::Ite, 0, 0,
                           static_cast<unsigned char>(IPL_DEF), 0, 0},
                          where);
        }
        static void
        weights(Model& m, const IntArgs& values, const IntArgs& weights, SetRef x, IntRef total) {
            const char* where = "weights(Model)";
            ModelDetail::Store& s = construction_store(Access::store(m), where);
            if (values.size() != weights.size())
                throw Set::ArgumentSizeMismatch(where);
            if (values.size() > std::numeric_limits<std::uint32_t>::max())
                throw ModelLimitExceeded(std::string(where) + ": too many values");
            validate_set(s, x.id(), where);
            validate_int(s, total.id(), where);
            for (int i = 0; i < values.size(); i++) {
                Set::Limits::check(values[i], where);
                Int::Limits::check(weights[i], where);
            }
            ModelDetail::StoreEdit edit(s, where);
            auto& sets = edit.family(s.sets);
            // Values and weights run parallel.
            const std::uint32_t first = edit.reserve(sets.values, values.size());
            (void)edit.reserve(sets.weights, weights.size());
            sets.values.append(values.begin(), values.end());
            sets.weights.append(weights.begin(), weights.end());
            const std::uint32_t record = edit.reserve(sets.records, 1);
            sets.records.push_back({handle_index(x.id()), handle_index(total.id()), first,
                                    static_cast<std::uint32_t>(values.size()), ModelDetail::SetOpcode::Weights, 0, 0,
                                    static_cast<unsigned char>(IPL_DEF), 0, 0});
            (void)edit.append_operation(ModelDetail::OperationKind::Set, record);
            edit.commit();
        }
        static void
        array(Model& m, ModelDetail::SetArrayRecord r, std::span<const SetRef> xs, std::span<const IntSet> ls,
              std::span<const BoolRef> ps, const SetRef* selector, const SetRef* result, const IntRef* index,
              const IntRef* index2, const IntSet* extra, const char* where) {
            auto& s = construction_store(Access::store(m), where);
            for (auto x : xs)
                validate_set(s, x.id(), where);
            if (!ps.empty() && ps.size() != xs.size())
                throw ModelInvalidArgument(std::string(where) + ": presence width mismatch");
            for (auto p : ps)
                validate_bool(s, p.id(), where);
            if (selector) {
                validate_set(s, selector->id(), where);
                r.selector = handle_index(selector->id());
            }
            if (result) {
                validate_set(s, result->id(), where);
                r.result = handle_index(result->id());
            }
            if (index) {
                validate_int(s, index->id(), where);
                r.selector = handle_index(index->id());
            }
            if (index2) {
                validate_int(s, index2->id(), where);
                r.selector2 = handle_index(index2->id());
            }
            for (const auto& v : ls)
                Set::Limits::check(v, where);
            if (extra)
                Set::Limits::check(*extra, where);
            std::size_t endpoints = extra ? 2 * static_cast<std::size_t>(extra->ranges()) : 0;
            for (const auto& v : ls)
                endpoints += 2 * static_cast<std::size_t>(v.ranges());
            ModelDetail::StoreEdit edit(s, where);
            auto& sets = edit.family(s.sets);
            r.first = edit.reserve(sets.array_sets, xs.size());
            r.count = static_cast<std::uint32_t>(xs.size());
            for (auto x : xs)
                sets.array_sets.push_back(handle_index(x.id()));
            r.presence_first = edit.reserve(sets.array_presences, ps.size());
            r.presence_count = static_cast<std::uint32_t>(ps.size());
            for (auto p : ps)
                sets.array_presences.push_back(handle_index(p.id()));
            (void)edit.reserve(sets.array_bounds, endpoints);
            r.literal_first = edit.reserve(sets.array_literals, ls.size());
            r.literal_count = static_cast<std::uint32_t>(ls.size());
            for (const auto& v : ls)
                sets.array_literals.push_back(
                    {append_ranges(sets.array_bounds, v), 0, static_cast<std::uint32_t>(v.ranges()), 0, 0});
            if (extra) {
                r.a = append_ranges(sets.array_bounds, *extra);
                r.b = static_cast<std::uint32_t>(extra->ranges());
            }
            const std::uint32_t record = edit.reserve(sets.array_records, 1);
            sets.array_records.push_back(r);
            (void)edit.append_operation(ModelDetail::OperationKind::SetArray, record);
            edit.commit();
        }
        static void
        array(Model& m, ModelDetail::SetArrayRecord r, std::span<const SetRef> xs, std::span<const IntSet> ls,
              const SetRef* selector, const SetRef* result, const IntRef* index, const IntRef* index2,
              const IntSet* extra, const char* where) {
            array(m, r, xs, ls, {}, selector, result, index, index2, extra, where);
        }
    };
    void
    ModelDetail::post_set_singleton(Model& model, IntRef integer, SetRef set) {
        SetRecorder::record(model, set.id(), integer.id(), SetOpcode::Singleton, 0, nullptr, "Model::compile");
    }
    void
    ModelDetail::post_set_algebra(Model& model, SetRef left, SetOpType op, SetRef right, SetRef result) {
        SetRecorder::algebra(model, left, right, result, static_cast<unsigned char>(op), "Model::compile");
    }
    void
    ModelDetail::post_set_extremum(Model& model, SetRef set, IntRef integer, bool minimum) {
        SetRecorder::record(model, set.id(), integer.id(), minimum ? SetOpcode::Minimum : SetOpcode::Maximum, 0,
                            nullptr, "Model::compile");
    }
    void
    ModelDetail::post_set_domain(Model& model, SetRef set, SetRelType relation, const IntSet& domain, BoolRef result) {
        SetRecorder::domain(model, set, relation, domain, result);
    }
    void
    ModelDetail::post_set_mixed(Model& model, SetRef set, IntRelType relation, IntRef integer, BoolRef result) {
        const Model::Reify reification = eqv(result);
        SetRecorder::record(model, set.id(), integer.id(), SetOpcode::Mixed, static_cast<unsigned char>(relation),
                            &reification, "Model::compile");
    }
    namespace {
        /// Record \a x \a rt \a y, reified by \a q when given.
        void
        record_set_relation(Model& m, Model::SetExpr x, SetRelType rt, Model::SetExpr y, const Model::Reify* q,
                            const char* where) {
            const SetRef a = ModelDetail::SetIdentity::require(std::move(x), "rel(Model,set): left", true);
            const SetRef b = ModelDetail::SetIdentity::require(std::move(y), "rel(Model,set): right", true);
            const unsigned int relation = enum_representation(rt);
            if (relation > static_cast<unsigned int>(SRT_GR))
                throw ModelInvalidArgument(std::string(where) + ": unsupported set relation");
            ModelDetail::SetRecorder::record(m, a.id(), b.id(), ModelDetail::SetOpcode::Relation,
                                             static_cast<unsigned char>(relation), q, where);
        }
    } // namespace
    void
    rel(Model& m, Model::SetExpr x, SetRelType rt, Model::SetExpr y) {
        record_set_relation(m, std::move(x), rt, std::move(y), nullptr, "rel(Model,set)");
    }
    void
    rel(Model& m, Model::SetExpr x, SetRelType rt, Model::SetExpr y, Model::Reify q) {
        record_set_relation(m, std::move(x), rt, std::move(y), &q, "rel(Model,set,reif)");
    }
    namespace {
        /*
         * Operands that a native posting materializes: check every operand
         * with validate_operand before materializing any with identity, so a
         * rejected posting leaves the model unchanged.
         */

        /// Check \a x: an identity of \a s, or an expression expr() accepts.
        void
        validate_operand(const ModelDetail::Store& s, const Model::IntExpr& x, const char* where) {
            if (!Access::valid(x) || ModelDetail::IntIdentity::is_plain(x)) {
                validate_int(s, ModelDetail::IntIdentity::require(x, where).id(), where);
                return;
            }
            ModelDetail::ExpressionNodeSet seen;
            ModelDetail::IntExpressionRecorder::validate_materialized(s, x, where, seen);
        }
        /// Check \a x: an identity of \a s, or an expression expr() accepts.
        void
        validate_operand(const ModelDetail::Store& s, const Model::SetExpr& x, const char* where) {
            if (!Access::node(x)) {
                validate_set(s, ModelDetail::SetIdentity::require(x, where).id(), where);
                return;
            }
            ModelDetail::ExpressionNodeSet seen;
            ModelDetail::SetExpressionRecorder::validate(s, x, where, seen);
        }
        /// Return the identity of the checked \a x, materialized unless it is one.
        IntRef
        identity(Model& m, const Model::IntExpr& x) {
            if (ModelDetail::IntIdentity::is_plain(x))
                return ModelDetail::IntIdentity::from_id(ModelDetail::IntIdentity::first_term(x).id);
            return ModelDetail::IntIdentity::from_id(expr(m, x).id());
        }
        /// Return the identity of the checked \a x, materialized unless it is one.
        SetRef
        identity(Model& m, const Model::SetExpr& x) {
            return ModelDetail::SetIdentity::from_id(Access::node(x) ? expr(m, x).id() : x.id());
        }

        /// Record the native relation \a x \a r \a s, reified by \a q when given.
        void
        record_int_set_relation(Model& m, const Model::IntExpr& x, SetRelType r, const Model::SetExpr& s,
                                const Model::Reify* q, const char* where) {
            const unsigned int relation = enum_representation(r);
            if (relation > static_cast<unsigned int>(SRT_GR))
                throw Set::UnknownRelation(where);
            const ModelDetail::Store& store = construction_store(Access::store(m), where);
            validate_operand(store, x, where);
            validate_operand(store, s, where);
            if (q)
                ModelDetail::ReificationValidator::validate(store, *q, where);
            const IntRef element = identity(m, x);
            const SetRef set = identity(m, s);
            ModelDetail::SetRecorder::record(m, element.id(), set.id(), ModelDetail::SetOpcode::Member,
                                             static_cast<unsigned char>(relation), q, where);
        }
    } // namespace
    void
    // NOLINTNEXTLINE(performance-unnecessary-value-param): the Model API takes expressions by value
    rel(Model& m, Model::IntExpr x, SetRelType r, Model::SetExpr s) {
        record_int_set_relation(m, x, r, s, nullptr, "rel(Model,int,set)");
    }
    void
    // NOLINTNEXTLINE(performance-unnecessary-value-param): the Model API takes expressions by value
    rel(Model& m, Model::IntExpr x, SetRelType r, Model::SetExpr s, Model::Reify q) {
        record_int_set_relation(m, x, r, s, &q, "rel(Model,int,set,reif)");
    }
    namespace {
        /// Record that \a x is the extremum \a opcode of \a s, reified by \a q when given.
        void
        record_set_extremum(Model& m, Model::SetExpr s, Model::IntExpr x, ModelDetail::SetOpcode opcode,
                            const Model::Reify* q, const char* where) {
            ModelDetail::SetRecorder::record(m, ModelDetail::SetIdentity::require(std::move(s), where).id(),
                                             ModelDetail::IntIdentity::require(std::move(x), where).id(), opcode, 0, q,
                                             where);
        }
    } // namespace
    void
    min(Model& m, Model::SetExpr s, Model::IntExpr x) {
        record_set_extremum(m, std::move(s), std::move(x), ModelDetail::SetOpcode::Minimum, nullptr, "min(Model,set)");
    }
    void
    min(Model& m, Model::SetExpr s, Model::IntExpr x, Model::Reify q) {
        record_set_extremum(m, std::move(s), std::move(x), ModelDetail::SetOpcode::Minimum, &q, "min(Model,set,reif)");
    }
    void
    max(Model& m, Model::SetExpr s, Model::IntExpr x) {
        record_set_extremum(m, std::move(s), std::move(x), ModelDetail::SetOpcode::Maximum, nullptr, "max(Model,set)");
    }
    void
    max(Model& m, Model::SetExpr s, Model::IntExpr x, Model::Reify q) {
        record_set_extremum(m, std::move(s), std::move(x), ModelDetail::SetOpcode::Maximum, &q, "max(Model,set,reif)");
    }
    void
    ite(Model& m, Model::BoolExpr b, Model::SetExpr x, Model::SetExpr y, Model::SetExpr z) {
        const char* where = "ite(Model,set)";
        ModelDetail::SetRecorder::ite(m, ModelDetail::BoolIdentity::require(std::move(b), where),
                                      ModelDetail::SetIdentity::require(std::move(x), where),
                                      ModelDetail::SetIdentity::require(std::move(y), where),
                                      ModelDetail::SetIdentity::require(std::move(z), where), where);
    }
    void
    cardinality(Model& m, Model::SetExpr a, Model::IntExpr x) {
        ModelDetail::SetRecorder::record(
            m, ModelDetail::SetIdentity::require(std::move(a), "cardinality(Model): set", true).id(),
            ModelDetail::IntIdentity::require(std::move(x), "cardinality(Model): result", true).id(),
            ModelDetail::SetOpcode::Cardinality, 0, nullptr, "cardinality(Model,set)");
    }

    namespace {
        /// Return the declared upper bound of the set \a x in \a s.
        IntSet
        declared_lub(const ModelDetail::Store& s, SetRef x) {
            const ModelDetail::SetDomain& d = s.sets->domains[handle_index(x.id())];
            const int* lub = s.sets->bounds.data() + d.first + 2 * static_cast<std::size_t>(d.glb_ranges);
            return IntSet(reinterpret_cast<const int (*)[2]>(lub), static_cast<int>(d.lub_ranges));
        }
        /// Return an upper bound on \a x \a op \a y from the declared bounds in \a s, as native posting does.
        IntSet
        operation_lub(const ModelDetail::Store& s, SetRef x, SetOpType op, SetRef y) {
            IntSet x_lub = declared_lub(s, x);
            if (op == SOT_MINUS)
                return x_lub;
            const IntSet y_lub = declared_lub(s, y);
            IntSetRanges x_ranges(x_lub);
            IntSetRanges y_ranges(y_lub);
            if (op == SOT_INTERSECTION) {
                Iter::Ranges::Inter<IntSetRanges, IntSetRanges> lub(x_ranges, y_ranges);
                return IntSet(lub);
            }
            Iter::Ranges::Union<IntSetRanges, IntSetRanges> lub(x_ranges, y_ranges);
            return IntSet(lub);
        }
    } // namespace

    void
    rel(Model& m, Model::SetExpr x, SetOpType op, Model::SetExpr y, SetRelType r, Model::SetExpr z) {
        const char* where = "rel(Model,set-operation)";
        const SetRef left = ModelDetail::SetIdentity::require(std::move(x), where);
        const SetRef right = ModelDetail::SetIdentity::require(std::move(y), where);
        const SetRef result = ModelDetail::SetIdentity::require(std::move(z), where);
        switch (op) {
        case SOT_UNION:
        case SOT_DISJOINT_UNION:
        case SOT_INTERSECTION:
        case SOT_MINUS:
            break;
        default:
            throw Set::UnknownOperation(where);
        }
        if (r == SRT_EQ) {
            ModelDetail::SetRecorder::algebra(m, left, right, result, static_cast<unsigned char>(op), where);
            return;
        }
        // The store records x op y = t exactly; other relations compare t with z.
        const ModelDetail::Store& s = construction_store(Access::store(m), where);
        validate_set(s, left.id(), where);
        validate_set(s, right.id(), where);
        validate_set(s, result.id(), where);
        if (r > SRT_GR)
            throw Set::UnknownRelation(where);
        // The order propagators walk every value of the upper bound of t.
        const SetRef combined =
            ModelDetail::SetIdentity::require(m.set_aux(IntSet::empty, operation_lub(s, left, op, right)), where);
        ModelDetail::SetRecorder::algebra(m, left, right, combined, static_cast<unsigned char>(op), where);
        rel(m, combined, r, result);
    }
    void
    set_symmetric_difference(Model& m, Model::SetExpr x, Model::SetExpr y, Model::SetExpr z) {
        const char* where = "set_symmetric_difference(Model)";
        ModelDetail::SetRecorder::algebra(m, ModelDetail::SetIdentity::require(std::move(x), where),
                                          ModelDetail::SetIdentity::require(std::move(y), where),
                                          ModelDetail::SetIdentity::require(std::move(z), where), 255, where);
    }
    namespace {
        ModelDetail::SetGlobalRecord
        sgr(ModelDetail::SetGlobalKind k, IntRelType r, IntPropLevel p, const char* where) {
            if (k == ModelDetail::SetGlobalKind::Count)
                validate_relation(r, where);
            validate_propagation_level(p, where);
            return {0, 0, 0, 0, 0, 0, 0, 0, 0, k, static_cast<unsigned char>(r), 0, 0, static_cast<unsigned char>(p)};
        }
    } // namespace
    void
    disjoint(Model& m, const Model::SetExprArgs& x) {
        const char* where = "disjoint(Model)";
        ModelDetail::SetRecorder::global(m, sgr(ModelDetail::SetGlobalKind::PairwiseDisjoint, IRT_EQ, IPL_DEF, where),
                                         ModelDetail::view(ModelDetail::SetIdentity::extract(x, where)), {}, {}, {},
                                         nullptr, where);
    }
    void
    distinct(Model& m, const Model::SetExprArgs& x) {
        const char* where = "distinct(Model,set)";
        ModelDetail::SetRecorder::global(m, sgr(ModelDetail::SetGlobalKind::PairwiseDistinct, IRT_EQ, IPL_DEF, where),
                                         ModelDetail::view(ModelDetail::SetIdentity::extract(x, where)), {}, {}, {},
                                         nullptr, where);
    }
    void
    weights(Model& m, const IntArgs& elements, const IntArgs& weights, Model::SetExpr x, Model::IntExpr y) {
        const char* where = "weights(Model)";
        ModelDetail::SetRecorder::weights(m, elements, weights, ModelDetail::SetIdentity::require(std::move(x), where),
                                          ModelDetail::IntIdentity::require(std::move(y), where));
    }
    namespace {
        ModelDetail::Pool<int>
        literal_ranges(const IntSet& value) {
            ModelDetail::Pool<int> result;
            for (IntSetRanges r(value); r(); ++r) {
                result.push_back(r.min());
                result.push_back(r.max());
            }
            return result;
        }
        /// The identities of \a sets followed by the identity of \a value.
        ModelDetail::Pool<SetRef>
        with_value(const Model::SetExprArgs& sets, const Model::SetExpr& value, const char* where) {
            ModelDetail::Pool<SetRef> y = ModelDetail::SetIdentity::extract(sets, where);
            y.push_back(ModelDetail::SetIdentity::require(value, where));
            return y;
        }
        /// Record count(\a x = \a v) \a r \a n, reified by \a q when given.
        void
        record_set_count(Model& m, const Model::SetExprArgs& x, const Model::SetExpr& v, IntRelType r, Model::IntExpr n,
                         const Model::Reify* q, IntPropLevel p, const char* where) {
            ModelDetail::SetRecorder::global(
                m, sgr(ModelDetail::SetGlobalKind::Count, r, p, where), ModelDetail::view(with_value(x, v, where)),
                ModelDetail::view(ModelDetail::Pool<IntRef>{ModelDetail::IntIdentity::require(std::move(n), where)}),
                {}, {}, q, where);
        }
        /// Record count(\a x = \a v) \a r \a n for constants, reified by \a q when given.
        void
        record_set_count(Model& m, const Model::SetExprArgs& x, const IntSet& v, IntRelType r, int n,
                         const Model::Reify* q, IntPropLevel p, const char* where) {
            Set::Limits::check(v, where);
            Int::Limits::check(n, where);
            auto g = sgr(ModelDetail::SetGlobalKind::Count, r, p, where);
            g.flags = ModelDetail::SetGlobalFlag::constant_sets | ModelDetail::SetGlobalFlag::constant_result;
            ModelDetail::SetRecorder::global(m, g, ModelDetail::view(ModelDetail::SetIdentity::extract(x, where)), {},
                                             ModelDetail::view(literal_ranges(v)), std::span<const int>(&n, 1), q,
                                             where);
        }
        /// Check that the cover values are within limits and strictly increasing.
        void
        validate_cover(const IntArgs& cover, const char* where) {
            for (int i = 0; i < cover.size(); i++) {
                Set::Limits::check(cover[i], where);
                if (i && cover[i - 1] >= cover[i])
                    throw ModelInvalidArgument(std::string(where) + ": cover values must be strictly increasing");
            }
        }
    } // namespace
    void
    count(Model& m, const Model::SetExprArgs& x, const Model::SetExpr& v, IntRelType r, Model::IntExpr n,
          IntPropLevel p) {
        record_set_count(m, x, v, r, std::move(n), nullptr, p, "count(Model,set)");
    }
    void
    count(Model& m, const Model::SetExprArgs& x, const Model::SetExpr& v, IntRelType r, Model::IntExpr n,
          Model::Reify q, IntPropLevel p) {
        record_set_count(m, x, v, r, std::move(n), &q, p, "count(Model,set,reified)");
    }
    void
    count(Model& m, const Model::SetExprArgs& x, const IntSet& v, IntRelType r, int n, IntPropLevel p) {
        record_set_count(m, x, v, r, n, nullptr, p, "count(Model,set,literal)");
    }
    void
    count(Model& m, const Model::SetExprArgs& x, const IntSet& v, IntRelType r, int n, Model::Reify reif,
          IntPropLevel p) {
        record_set_count(m, x, v, r, n, &reif, p, "count(Model,set,literal,reified)");
    }
    void
    global_cardinality(Model& m, const Model::SetExprArgs& x, const IntArgs& cover, const Model::IntExprArgs& counts,
                       bool closed, IntPropLevel p) {
        const char* where = "global_cardinality(Model,set)";
        const ModelDetail::Pool<SetRef> sets = ModelDetail::SetIdentity::extract(x, where);
        const ModelDetail::Pool<IntRef> occurrences = ModelDetail::IntIdentity::extract(counts, where);
        if (cover.size() != counts.size())
            throw Set::ArgumentSizeMismatch(where);
        validate_cover(cover, where);
        const ModelDetail::Pool<int> values(cover.begin(), cover.end());
        auto q = sgr(ModelDetail::SetGlobalKind::Gcc, IRT_EQ, p, where);
        if (closed)
            q.flags = ModelDetail::SetGlobalFlag::closed;
        ModelDetail::SetRecorder::global(m, q, ModelDetail::view(sets), ModelDetail::view(occurrences),
                                         ModelDetail::view(values), {}, nullptr, where);
    }
    void
    global_cardinality(Model& m, const Model::SetExprArgs& x, const IntArgs& cover, const IntArgs& low,
                       const IntArgs& up, bool closed, IntPropLevel p) {
        const char* where = "global_cardinality(Model,set,bounds)";
        const ModelDetail::Pool<SetRef> sets = ModelDetail::SetIdentity::extract(x, where);
        if (cover.size() != low.size() || cover.size() != up.size())
            throw Set::ArgumentSizeMismatch(where);
        validate_cover(cover, where);
        for (int i = 0; i < cover.size(); i++)
            if (low[i] > up[i] || low[i] < 0 || up[i] > x.size())
                throw ModelInvalidArgument(std::string(where) + ": invalid occurrence bounds");
        const ModelDetail::Pool<int> values(cover.begin(), cover.end());
        ModelDetail::Pool<int> bounds;
        bounds.reserve(2U * static_cast<std::size_t>(cover.size()));
        for (int i = 0; i < cover.size(); i++) {
            bounds.push_back(low[i]);
            bounds.push_back(up[i]);
        }
        auto q = sgr(ModelDetail::SetGlobalKind::GccBounds, IRT_EQ, p, where);
        if (closed)
            q.flags = ModelDetail::SetGlobalFlag::closed;
        ModelDetail::SetRecorder::global(m, q, ModelDetail::view(sets), {}, ModelDetail::view(values),
                                         ModelDetail::view(bounds), nullptr, where);
    }
    void
    sum_pred(Model& m, const Model::IntExpr& index, const IntSetArgs& sets, const IntArgs& coefficients,
             const Model::IntExpr& total) {
        const char* where = "sum_pred(Model)";
        const IntRef selector = ModelDetail::IntIdentity::extract(index, where);
        const IntRef sum_variable = ModelDetail::IntIdentity::extract(total, where);
        if (sets.size() == 0)
            throw ModelInvalidArgument("sum_pred(Model): empty set array");
        for (int coefficient : coefficients)
            Int::Limits::check(coefficient, where);
        ModelDetail::Pool<int> values;
        values.reserve(static_cast<std::size_t>(sets.size()));
        for (const auto& set : sets) {
            std::int64_t sum = 0;
            for (IntSetValues v(set); v(); ++v) {
                if (v.val() < 0 || v.val() >= coefficients.size())
                    throw ModelOutOfRange("sum_pred(Model): set member outside coefficients");
                sum += coefficients[v.val()];
            }
            if (sum < Int::Limits::min || sum > Int::Limits::max)
                throw ModelLimitExceeded("sum_pred(Model): sum overflow");
            values.push_back(static_cast<int>(sum));
        }
        const IntRef integers[] = {selector, sum_variable};
        ModelDetail::SetRecorder::global(m, sgr(ModelDetail::SetGlobalKind::SumPred, IRT_EQ, IPL_DEF, where), {},
                                         std::span<const IntRef>(integers, 2), ModelDetail::view(values), {}, nullptr,
                                         where);
    }
    namespace {
        ModelDetail::SetArrayRecord
        sar(ModelDetail::SetArrayKind k, IntPropLevel p, const char* where) {
            validate_propagation_level(p, where);
            return {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, k, 0, static_cast<unsigned char>(p), 0};
        }
    } // namespace
    void
    member(Model& m, const Model::SetExprArgs& x, Model::SetExpr y) {
        const char* where = "member(Model,set array)";
        const SetRef value = ModelDetail::SetIdentity::require(std::move(y), where);
        auto r = sar(ModelDetail::SetArrayKind::Member, IPL_DEF, where);
        r.flags = ModelDetail::SetArrayFlag::set_selector;
        ModelDetail::SetRecorder::array(m, r, ModelDetail::view(ModelDetail::SetIdentity::extract(x, where)), {}, {},
                                        &value, nullptr, nullptr, nullptr, nullptr, where);
    }
    void
    member(Model& m, const Model::OptionalSetExprArgs& x, Model::SetExpr y) {
        const char* where = "member(Model,optional set array)";
        const SetRef value = ModelDetail::SetIdentity::require(std::move(y), where);
        const auto split = ModelDetail::parallel_presence(x, where);
        auto r = sar(ModelDetail::SetArrayKind::Member, IPL_DEF, where);
        r.flags = ModelDetail::SetArrayFlag::set_selector | ModelDetail::SetArrayFlag::optional;
        ModelDetail::SetRecorder::array(m, r, ModelDetail::view(split.values), {}, ModelDetail::view(split.presences),
                                        &value, nullptr, nullptr, nullptr, nullptr, where);
    }
    void
    precede(Model& m, const Model::SetExprArgs& x, int a, int b) {
        const char* where = "precede(Model,set)";
        const ModelDetail::Pool<SetRef> sets = ModelDetail::SetIdentity::extract(x, where);
        Set::Limits::check(a, where);
        Set::Limits::check(b, where);
        auto r = sar(ModelDetail::SetArrayKind::Precede, IPL_DEF, where);
        r.a = a;
        r.b = b;
        ModelDetail::SetRecorder::array(m, r, ModelDetail::view(sets), {}, {}, nullptr, nullptr, nullptr, nullptr,
                                        nullptr, where);
    }
    void
    precede(Model& m, const Model::SetExprArgs& x, const IntArgs& c) {
        // Check every value first, so a failed post records no pair.
        for (int v : c)
            Set::Limits::check(v, "precede(Model,set)");
        for (int i = 1; i < c.size(); i++)
            precede(m, x, c[i - 1], c[i]);
    }
    void
    precede(Model& m, const Model::OptionalSetExprArgs& x, int a, int b) {
        const char* where = "precede(Model,optional set)";
        Set::Limits::check(a, where);
        Set::Limits::check(b, where);
        const auto split = ModelDetail::parallel_presence(x, where);
        auto r = sar(ModelDetail::SetArrayKind::Precede, IPL_DEF, where);
        r.a = a;
        r.b = b;
        r.flags = ModelDetail::SetArrayFlag::optional;
        ModelDetail::SetRecorder::array(m, r, ModelDetail::view(split.values), {}, ModelDetail::view(split.presences),
                                        nullptr, nullptr, nullptr, nullptr, nullptr, where);
    }
    void
    precede(Model& m, const Model::OptionalSetExprArgs& x, const IntArgs& c) {
        // Check every value first, so a failed post records no pair.
        for (int v : c)
            Set::Limits::check(v, "precede(Model,optional set)");
        for (int i = 1; i < c.size(); i++)
            precede(m, x, c[i - 1], c[i]);
    }
    void
    element(Model& m, const Model::SetExprArgs& x, Model::IntExpr index, int o, Model::SetExpr result) {
        const char* where = "element(Model,set)";
        const IntRef i = ModelDetail::IntIdentity::require(std::move(index), where);
        const SetRef z = ModelDetail::SetIdentity::require(std::move(result), where);
        if (x.size() == 0)
            throw Set::TooFewArguments(where);
        validate_element_indices(o, static_cast<std::size_t>(x.size()), where);
        auto r = sar(ModelDetail::SetArrayKind::ElementVar, IPL_DEF, where);
        r.offset = o;
        r.flags = ModelDetail::SetArrayFlag::set_result | ModelDetail::SetArrayFlag::int_selector;
        ModelDetail::SetRecorder::array(m, r, ModelDetail::view(ModelDetail::SetIdentity::extract(x, where)), {}, {},
                                        nullptr, &z, &i, nullptr, nullptr, where);
    }
    void
    element(Model& m, const IntSetArgs& x, Model::IntExpr index, int o, Model::SetExpr result) {
        const char* where = "element(Model,set literal)";
        const IntRef i = ModelDetail::IntIdentity::require(std::move(index), where);
        const SetRef z = ModelDetail::SetIdentity::require(std::move(result), where);
        if (x.size() == 0)
            throw Set::TooFewArguments(where);
        validate_element_indices(o, static_cast<std::size_t>(x.size()), where);
        auto r = sar(ModelDetail::SetArrayKind::ElementConst, IPL_DEF, where);
        r.offset = o;
        r.flags = ModelDetail::SetArrayFlag::set_result | ModelDetail::SetArrayFlag::int_selector;
        ModelDetail::SetRecorder::array(m, r, {}, ModelDetail::view(x), {}, nullptr, &z, &i, nullptr, nullptr, where);
    }
    namespace {
        /// The record of a two-dimensional set element, checking the
        /// dimensions against the \a size entries and that the column and
        /// row indices are integer values.
        ModelDetail::SetArrayRecord
        matrix_element_record(ModelDetail::SetArrayKind kind, std::size_t size, int co, std::uint32_t w, int ro,
                              std::uint32_t h, IntPropLevel p, const char* where) {
            if (!w || !h || w > static_cast<std::uint32_t>(INT_MAX) || static_cast<std::uint64_t>(w) * h != size)
                throw ModelInvalidArgument(std::string(where) + ": invalid dimensions");
            validate_element_indices(co, w, where);
            validate_element_indices(ro, h, where);
            auto r = sar(kind, p, where);
            r.offset = co;
            r.offset2 = ro;
            r.width = w;
            r.height = h;
            r.flags = ModelDetail::SetArrayFlag::set_result | ModelDetail::SetArrayFlag::int_selector |
                      ModelDetail::SetArrayFlag::row_selector;
            return r;
        }
    } // namespace
    void
    element(Model& m, const Model::SetExprArgs& x, Model::IntExpr column, int co, std::uint32_t w, Model::IntExpr row,
            int ro, std::uint32_t h, Model::SetExpr result) {
        const char* where = "element(Model,set,2d)";
        const IntRef c = ModelDetail::IntIdentity::require(std::move(column), where);
        const IntRef i = ModelDetail::IntIdentity::require(std::move(row), where);
        const SetRef z = ModelDetail::SetIdentity::require(std::move(result), where);
        const ModelDetail::Pool<SetRef> sets = ModelDetail::SetIdentity::extract(x, where);
        auto r =
            matrix_element_record(ModelDetail::SetArrayKind::ElementVar, sets.size(), co, w, ro, h, IPL_DEF, where);
        ModelDetail::SetRecorder::array(m, r, ModelDetail::view(sets), {}, nullptr, &z, &c, &i, nullptr, where);
    }
    void
    element(Model& m, const IntSetArgs& x, Model::IntExpr column, int co, std::uint32_t w, Model::IntExpr row, int ro,
            std::uint32_t h, Model::SetExpr result) {
        const char* where = "element(Model,set literal,2d)";
        const IntRef c = ModelDetail::IntIdentity::require(std::move(column), where);
        const IntRef i = ModelDetail::IntIdentity::require(std::move(row), where);
        const SetRef z = ModelDetail::SetIdentity::require(std::move(result), where);
        auto r = matrix_element_record(ModelDetail::SetArrayKind::ElementConst, static_cast<std::size_t>(x.size()), co,
                                       w, ro, h, IPL_DEF, where);
        ModelDetail::SetRecorder::array(m, r, {}, ModelDetail::view(x), nullptr, &z, &c, &i, nullptr, where);
    }
    namespace {
        /// Record the selection with \a op of the sets \a x, or of the
        /// constant sets \a c, at the elements of \a selector minus \a offset.
        void
        record_select(Model& m, SetOpType op, const Model::SetExprArgs* x, std::optional<std::span<const IntSet>> c,
                      int offset, Model::SetExpr selector, Model::SetExpr result, const IntSet& u, IntPropLevel p,
                      const char* where) {
            const SetRef s = ModelDetail::SetIdentity::require(std::move(selector), where);
            const SetRef z = ModelDetail::SetIdentity::require(std::move(result), where);
            const ModelDetail::Pool<SetRef> sets =
                x ? ModelDetail::SetIdentity::extract(*x, where) : ModelDetail::Pool<SetRef>();
            if (op != SOT_UNION && op != SOT_INTERSECTION && op != SOT_DISJOINT_UNION)
                throw ModelInvalidArgument(std::string(where) + ": unsupported set operation");
            Int::Limits::nonnegative(offset, where);
            Set::Limits::check(offset, where);
            auto r = sar(x ? ModelDetail::SetArrayKind::SelectVar : ModelDetail::SetArrayKind::SelectConst, p, where);
            r.op = static_cast<unsigned char>(op);
            r.offset = offset;
            r.flags = ModelDetail::SetArrayFlag::set_selector | ModelDetail::SetArrayFlag::set_result;
            ModelDetail::SetRecorder::array(m, r, ModelDetail::view(sets), c ? *c : std::span<const IntSet>(), &s, &z,
                                            nullptr, nullptr, &u, where);
        }
    } // namespace
    void
    element(Model& m, SetOpType op, const Model::SetExprArgs& x, Model::SetExpr selector, Model::SetExpr result,
            const IntSet& u) {
        record_select(m, op, &x, std::nullopt, 0, std::move(selector), std::move(result), u, IPL_DEF,
                      "element(Model,set operation)");
    }
    void
    element(Model& m, SetOpType op, const IntSetArgs& x, Model::SetExpr selector, Model::SetExpr result,
            const IntSet& u) {
        record_select(m, op, nullptr, ModelDetail::view(x), 0, std::move(selector), std::move(result), u, IPL_DEF,
                      "element(Model,set operation literal)");
    }
    void
    // NOLINTNEXTLINE(performance-unnecessary-value-param): the Model API takes expressions by value
    rel(Model& m, SetOpType op, const Model::SetExprArgs& x, Model::SetExpr result) {
        const char* where = "rel(Model,set operation)";
        const ModelDetail::Pool<SetRef> sets = ModelDetail::SetIdentity::extract(x, where);
        if (op != SOT_UNION && op != SOT_DISJOINT_UNION && op != SOT_INTERSECTION)
            throw ModelInvalidArgument("rel(Model,set operation): unsupported set operation");
        auto r = sar(op == SOT_INTERSECTION ? ModelDetail::SetArrayKind::Intersect : ModelDetail::SetArrayKind::Union,
                     IPL_DEF, where);
        const ModelDetail::Store& s = construction_store(Access::store(m), where);
        for (const SetRef set : sets)
            validate_set(s, set.id(), where);
        validate_operand(s, result, where);
        const SetRef z = identity(m, result);
        // A disjoint union is a Union record whose op is SOT_DISJOINT_UNION.
        if (op == SOT_DISJOINT_UNION)
            r.op = static_cast<unsigned char>(SOT_DISJOINT_UNION);
        r.flags = ModelDetail::SetArrayFlag::set_result;
        ModelDetail::SetRecorder::array(m, r, ModelDetail::view(sets), {}, nullptr, &z, nullptr, nullptr, nullptr,
                                        where);
    }
    void
    convex(Model& m, Model::SetExpr x) {
        const char* where = "convex(Model)";
        const SetRef set = ModelDetail::SetIdentity::require(std::move(x), where);
        auto r = sar(ModelDetail::SetArrayKind::Convex, IPL_DEF, where);
        ModelDetail::SetRecorder::array(m, r, std::span<const SetRef>(&set, 1), {}, nullptr, nullptr, nullptr, nullptr,
                                        nullptr, where);
    }
    void
    convex(Model& m, Model::SetExpr x, Model::SetExpr hull) {
        const char* where = "convex(Model,hull)";
        ModelDetail::SetRecorder::record(m, ModelDetail::SetIdentity::require(std::move(x), where).id(),
                                         ModelDetail::SetIdentity::require(std::move(hull), where).id(),
                                         ModelDetail::SetOpcode::ConvexHull, 0, nullptr, where);
    }
    void
    atmost_one(Model& m, const Model::SetExprArgs& x, unsigned int c) {
        const char* where = "atmostOne(Model)";
        Set::Limits::check(c, where);
        auto r = sar(ModelDetail::SetArrayKind::AtmostOne, IPL_DEF, where);
        r.a = static_cast<int>(c);
        ModelDetail::SetRecorder::array(m, r, ModelDetail::view(ModelDetail::SetIdentity::extract(x, where)), {},
                                        nullptr, nullptr, nullptr, nullptr, nullptr, where);
    }
    void
    sequence(Model& m, const Model::SetExprArgs& x) {
        const char* where = "sequence(Model)";
        const ModelDetail::Pool<SetRef> sets = ModelDetail::SetIdentity::extract(x, where);
        if (sets.empty())
            throw Set::TooFewArguments(where);
        auto r = sar(ModelDetail::SetArrayKind::Sequence, IPL_DEF, where);
        ModelDetail::SetRecorder::array(m, r, ModelDetail::view(sets), {}, nullptr, nullptr, nullptr, nullptr, nullptr,
                                        where);
    }
    void
    sequence(Model& m, const Model::SetExprArgs& x, Model::SetExpr y) {
        const char* where = "sequence(Model,union)";
        const SetRef u = ModelDetail::SetIdentity::require(std::move(y), where);
        const ModelDetail::Pool<SetRef> sets = ModelDetail::SetIdentity::extract(x, where);
        auto r = sar(ModelDetail::SetArrayKind::SequenceUnion, IPL_DEF, where);
        r.flags = ModelDetail::SetArrayFlag::set_selector;
        ModelDetail::SetRecorder::array(m, r, ModelDetail::view(sets), {}, &u, nullptr, nullptr, nullptr, nullptr,
                                        where);
    }
    namespace {
        /// Throw Set::OutOfLimits unless offset \a o and the \a n positions
        /// from it lie within the set limits.
        void
        check_positions(int o, std::size_t n, const char* where) {
            if (n) {
                auto z = static_cast<std::int64_t>(o) + static_cast<std::int64_t>(n) - 1;
                if (z < Set::Limits::min || z > Set::Limits::max)
                    throw Set::OutOfLimits(where);
            }
        }
        void
        set_channel_record(Model& m, ModelDetail::SetChannelKind kind, std::span<const IntRef> iv,
                           std::span<const BoolRef> bv, std::span<const SetRef> a, std::span<const SetRef> b,
                           SetRef selector, SetRef result, int ao, int bo, IntPropLevel p, const char* where,
                           ModelDetail::RootsSizing sizing = ModelDetail::RootsSizing::Native) {
            auto& s = construction_store(Access::store(m), where);
            validate_propagation_level(p, where);
            for (auto v : iv)
                validate_int(s, v.id(), where);
            for (auto v : bv)
                validate_bool(s, v.id(), where);
            for (auto v : a)
                validate_set(s, v.id(), where);
            for (auto v : b)
                validate_set(s, v.id(), where);
            if (selector.id() != 0)
                validate_set(s, selector.id(), where);
            if (result.id() != 0)
                validate_set(s, result.id(), where);
            Set::Limits::check(ao, where);
            Set::Limits::check(bo, where);
            const std::size_t first_count = kind == ModelDetail::SetChannelKind::BoolSet      ? bv.size()
                                            : kind == ModelDetail::SetChannelKind::SetInverse ? a.size()
                                                                                              : iv.size();
            check_positions(ao, first_count, where);
            check_positions(bo, b.size(), where);
            ModelDetail::StoreEdit edit(s, where);
            auto& sets = edit.family(s.sets);
            const std::uint32_t int_first = edit.reserve(sets.channel_ints, iv.size());
            for (auto v : iv)
                sets.channel_ints.push_back(handle_index(v.id()));
            const std::uint32_t bool_first = edit.reserve(sets.channel_bools, bv.size());
            for (auto v : bv)
                sets.channel_bools.push_back(handle_index(v.id()));
            const std::uint32_t set_first = edit.reserve(sets.channel_sets, a.size() + b.size());
            for (auto v : a)
                sets.channel_sets.push_back(handle_index(v.id()));
            for (auto v : b)
                sets.channel_sets.push_back(handle_index(v.id()));
            const auto second = static_cast<std::uint32_t>(set_first + a.size());
            const std::uint32_t record = edit.reserve(sets.channel_records, 1);
            sets.channel_records.push_back(
                {kind == ModelDetail::SetChannelKind::SetInverse ? set_first
                 : kind == ModelDetail::SetChannelKind::BoolSet  ? bool_first
                                                                 : int_first,
                 static_cast<std::uint32_t>(first_count), second, static_cast<std::uint32_t>(b.size()),
                 selector.id() != 0 ? handle_index(selector.id()) : 0, result.id() != 0 ? handle_index(result.id()) : 0,
                 ao, bo, kind, static_cast<unsigned char>(p), sizing, 0});
            (void)edit.append_operation(ModelDetail::OperationKind::SetChannel, record);
            edit.commit();
        }
        /// Record the channel of integers \a x from \a xo to sets \a y from \a yo.
        void
        record_int_set_channel(Model& m, const Model::IntExprArgs& x, int xo, const Model::SetExprArgs& y, int yo,
                               IntPropLevel p, const char* where) {
            set_channel_record(
                m, ModelDetail::SetChannelKind::IntSet, ModelDetail::view(ModelDetail::IntIdentity::extract(x, where)),
                {}, {}, ModelDetail::view(ModelDetail::SetIdentity::extract(y, where)), {}, {}, xo, yo, p, where);
        }
        /// Record the inverse channel of sets \a x from \a xo and \a y from \a yo.
        void
        record_inverse_set(Model& m, const Model::SetExprArgs& x, const Model::SetExprArgs& y, int xo, int yo,
                           IntPropLevel p, const char* where) {
            set_channel_record(m, ModelDetail::SetChannelKind::SetInverse, {}, {},
                               ModelDetail::view(ModelDetail::SetIdentity::extract(x, where)),
                               ModelDetail::view(ModelDetail::SetIdentity::extract(y, where)), {}, {}, xo, yo, p,
                               where);
        }
        /// Record range or roots \a kind of \a x from \a o with selector \a s and result \a t.
        void
        record_positions(Model& m, ModelDetail::SetChannelKind kind, const Model::IntExprArgs& x, int o,
                         Model::SetExpr s, Model::SetExpr t, IntPropLevel p, const char* where,
                         ModelDetail::RootsSizing sizing = ModelDetail::RootsSizing::Native) {
            const SetRef selector = ModelDetail::SetIdentity::require(std::move(s), where);
            const SetRef result = ModelDetail::SetIdentity::require(std::move(t), where);
            set_channel_record(m, kind, ModelDetail::view(ModelDetail::IntIdentity::extract(x, where)), {}, {}, {},
                               selector, result, o, 0, p, where, sizing);
        }
    } // namespace
    void
    channel_sorted(Model& m, const Model::IntExprArgs& x, Model::SetExpr y) {
        const char* where = "channelSorted(Model)";
        const SetRef set = ModelDetail::SetIdentity::require(std::move(y), where);
        const ModelDetail::Pool<IntRef> integers = ModelDetail::IntIdentity::extract(x, where);
        if (integers.empty())
            throw ModelInvalidArgument("channelSorted(Model): empty integer array");
        set_channel_record(m, ModelDetail::SetChannelKind::Sorted, ModelDetail::view(integers), {}, {}, {}, set, {}, 0,
                           0, IPL_DEF, where);
    }
    void
    channel(Model& m, const Model::IntExprArgs& x, const Model::SetExprArgs& y, IntPropLevel p) {
        record_int_set_channel(m, x, 0, y, 0, p, "channel(Model,int,set)");
    }
    void
    channel(Model& m, const Model::SetExprArgs& x, const Model::SetExprArgs& y) {
        record_inverse_set(m, x, y, 0, 0, IPL_DEF, "channel(Model,set,set)");
    }
    void
    channel(Model& m, const Model::BoolExprArgs& x, Model::SetExpr y) {
        const char* where = "channel(Model,bool,set)";
        const SetRef set = ModelDetail::SetIdentity::require(std::move(y), where);
        set_channel_record(m, ModelDetail::SetChannelKind::BoolSet, {},
                           ModelDetail::view(ModelDetail::BoolIdentity::extract(x, where)), {}, {}, set, {}, 0, 0,
                           IPL_DEF, where);
    }
    void
    range(Model& m, const Model::IntExprArgs& x, Model::SetExpr s, Model::SetExpr t) {
        record_positions(m, ModelDetail::SetChannelKind::Range, x, 0, std::move(s), std::move(t), IPL_DEF,
                         "range(Model)");
    }
    void
    roots(Model& m, const Model::IntExprArgs& x, Model::SetExpr s, Model::SetExpr t) {
        record_positions(m, ModelDetail::SetChannelKind::Roots, x, 0, std::move(s), std::move(t), IPL_DEF,
                         "roots(Model)");
    }

    void
    rel(Model& m, const Model::SetExprArgs& x, SetRelType r) {
        const char* where = "rel(Model,set-array)";
        const auto sets = ModelDetail::SetIdentity::extract(x, where);
        switch (r) {
        case SRT_EQ:
            ModelDetail::SetRecorder::global(m, sgr(ModelDetail::SetGlobalKind::PairwiseEqual, IRT_EQ, IPL_DEF, where),
                                             ModelDetail::view(sets), {}, {}, {}, nullptr, where);
            break;
        case SRT_LQ:
        case SRT_GQ:
            record_order(m, ModelDetail::view(sets), {}, {},
                         r == SRT_LQ ? ModelDetail::OrderOpcode::Increasing : ModelDetail::OrderOpcode::Decreasing,
                         ModelDetail::OrderKind::Set, 0, IPL_DEF, where);
            break;
        default:
            throw Set::UnknownRelation(where);
        }
    }
    void
    rel(Model& m, const Model::SetExprArgs& x, SetRelType r, const Model::SetExprArgs& y) {
        const char* where = "rel(Model,set-arrays)";
        const auto first = ModelDetail::SetIdentity::extract(x, where);
        const auto second = ModelDetail::SetIdentity::extract(y, where);
        const ModelDetail::OrderOpcode lex =
            r == SRT_LT || r == SRT_GR ? ModelDetail::OrderOpcode::LexLess : ModelDetail::OrderOpcode::LexLessEqual;
        switch (r) {
        case SRT_LT:
        case SRT_LQ:
            record_order(m, ModelDetail::view(first), ModelDetail::view(second), {}, lex, ModelDetail::OrderKind::Set,
                         0, IPL_DEF, where);
            break;
        case SRT_GR:
        case SRT_GQ:
            record_order(m, ModelDetail::view(second), ModelDetail::view(first), {}, lex, ModelDetail::OrderKind::Set,
                         0, IPL_DEF, where);
            break;
        default:
            throw Set::UnknownRelation(where);
        }
    }

    // FlatZinc frontend entry points declared in <gecode/model/flatzinc.hh>.
    void
    gecode_int_set_channel(Model& m, const Model::IntExprArgs& x, int xo, const Model::SetExprArgs& y, int yo,
                           IntPropLevel p) {
        record_int_set_channel(m, x, xo, y, yo, p, "gecode_int_set_channel(Model)");
    }
    void
    gecode_inverse_set(Model& m, const Model::SetExprArgs& x, const Model::SetExprArgs& y, int xo, int yo,
                       IntPropLevel p) {
        record_inverse_set(m, x, y, xo, yo, p, "gecode_inverse_set(Model)");
    }
    void
    gecode_link_set_to_booleans(Model& m, Model::SetExpr s, const Model::BoolExprArgs& b, int o, IntPropLevel p) {
        const char* where = "gecode_link_set_to_booleans(Model)";
        const SetRef set = ModelDetail::SetIdentity::require(std::move(s), where);
        set_channel_record(m, ModelDetail::SetChannelKind::BoolSet, {},
                           ModelDetail::view(ModelDetail::BoolIdentity::extract(b, where)), {}, {}, set, {}, o, 0, p,
                           where);
    }
    void
    gecode_array_set_element(Model& m, SetOpType op, const Model::SetExprArgs& x, int offset, Model::SetExpr selector,
                             Model::SetExpr result, const IntSet& u, IntPropLevel p) {
        record_select(m, op, &x, std::nullopt, offset, std::move(selector), std::move(result), u, p,
                      "gecode_array_set_element(Model)");
    }
    void
    gecode_array_set_element(Model& m, SetOpType op, const IntSetArgs& x, int offset, Model::SetExpr selector,
                             Model::SetExpr result, const IntSet& u, IntPropLevel p) {
        record_select(m, op, nullptr, ModelDetail::view(x), offset, std::move(selector), std::move(result), u, p,
                      "gecode_array_set_element(Model,literal)");
    }
    void
    gecode_range(Model& m, const Model::IntExprArgs& x, int o, Model::SetExpr s, Model::SetExpr t, IntPropLevel p) {
        record_positions(m, ModelDetail::SetChannelKind::Range, x, o, std::move(s), std::move(t), p,
                         "gecode_range(Model)");
    }
    void
    gecode_roots(Model& m, const Model::IntExprArgs& x, int o, Model::SetExpr s, Model::SetExpr t, IntPropLevel p) {
        record_positions(m, ModelDetail::SetChannelKind::Roots, x, o, std::move(s), std::move(t), p,
                         "gecode_roots(Model)", ModelDetail::RootsSizing::Exact);
    }

} // namespace Gecode

// STATISTICS: model-any
