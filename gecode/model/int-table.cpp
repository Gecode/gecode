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
#include <gecode/model/posting-internal.hpp>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    void
    ModelDetail::TableRecorder::domain(Model& model, ModelDetail::TableOpcode opcode, IntRef variable,
                                       const IntSet& domain, const Model::Reify* reify, IntPropLevel ipl,
                                       const char* where) {
        ModelDetail::construction_store(Access::store(model), where);
        validate_propagation_level(ipl, where);
        const std::uint64_t id = variable.id();
        TupleSet ranges(2);
        for (IntSetRanges r(domain); r(); ++r)
            ranges.add(IntArgs({r.min(), r.max()}));
        ranges.finalize();
        record(model, opcode, ModelTableKind::IntegerDomain, std::span<const std::uint64_t>(&id, 1), {}, &ranges, 0,
               reify, ipl, where);
    }

    void
    ModelDetail::TableRecorder::append_domains(StoreEdit& edit, Store& s, std::uint32_t first, std::size_t n,
                                               const IntSet& domain) {
        const std::size_t range_values = 2U * static_cast<std::size_t>(domain.ranges());
        auto& lookups = edit.family(s.lookups);
        std::uint32_t variable = edit.reserve(lookups.variables, n);
        std::uint32_t tuple = edit.reserve(lookups.tuples, n * range_values);
        std::uint32_t table = edit.reserve(lookups.tables, n);
        (void)edit.reserve(s.operations, n);
        for (std::size_t i = 0; i < n; i++) {
            lookups.variables.push_back(first + static_cast<std::uint32_t>(i));
            for (IntSetRanges r(domain); r(); ++r) {
                lookups.tuples.push_back(r.min());
                lookups.tuples.push_back(r.max());
            }
            lookups.tables.push_back({variable++,
                                      1,
                                      tuple,
                                      static_cast<std::uint32_t>(range_values),
                                      static_cast<std::uint32_t>(lookups.table_presences.size()),
                                      0,
                                      0,
                                      ModelDetail::TableOpcode::IntIn,
                                      ModelTableKind::IntegerDomain,
                                      0,
                                      0,
                                      static_cast<unsigned char>(IPL_DEF),
                                      0,
                                      {0, 0}});
            tuple += static_cast<std::uint32_t>(range_values);
            s.operations.push_back({table++, OperationKind::Table});
        }
    }

    void
    ModelDetail::TableRecorder::record(Model& model, ModelDetail::TableOpcode opcode, ModelTableKind kind,
                                       std::span<const std::uint64_t> variables,
                                       std::span<const std::uint64_t> presences, const TupleSet* tuples,
                                       std::uint64_t value, const Model::Reify* reify, IntPropLevel ipl,
                                       const char* where) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
        const bool boolean = kind == ModelTableKind::BooleanTable || kind == ModelTableKind::BooleanMember;
        const bool domain_kind = kind == ModelTableKind::IntegerDomain;
        const bool member_kind = kind == ModelTableKind::IntegerMember || kind == ModelTableKind::BooleanMember;
        validate_propagation_level(ipl, where);
        if (variables.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded(std::string(where) + ": too many variables");
        if (!presences.empty() && presences.size() != variables.size())
            throw Int::ArgumentSizeMismatch(where);
        for (std::uint64_t id : variables)
            boolean ? ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, id, where)
                    : ModelDetail::construction_validate<ModelDetail::IntFamily>(s, id, where);
        for (std::uint64_t id : presences)
            ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, id, where);
        if (member_kind)
            boolean ? ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, value, where)
                    : ModelDetail::construction_validate<ModelDetail::IntFamily>(s, value, where);
        if (!member_kind) {
            if (!tuples || !tuples->finalized())
                throw Int::NotYetFinalized(where);
            if (tuples->arity() != (domain_kind ? 2 : static_cast<int>(variables.size())))
                throw Int::ArgumentSizeMismatch(where);
            for (int row = 0; row < tuples->tuples(); row++)
                for (int column = 0; column < tuples->arity(); column++) {
                    const int tuple_value = (*tuples)[row][column];
                    Int::Limits::check(tuple_value, where);
                    if (boolean && !domain_kind && tuple_value != 0 && tuple_value != 1)
                        throw Int::NotZeroOne(where);
                }
        }
        std::uint64_t control = 0;
        unsigned char mode = 0, flags = 0;
        if (reify) {
            ModelDetail::ReificationValidator::validate(s, *reify, where);
            mode = Access::mode(*reify);
            flags |= 2;
            if (mode == std::to_underlying(RM_IMP)) {
                if (opcode == ModelDetail::TableOpcode::TableIntReif)
                    opcode = ModelDetail::TableOpcode::TableIntImp;
                else if (opcode == ModelDetail::TableOpcode::TableBoolReif)
                    opcode = ModelDetail::TableOpcode::TableBoolImp;
                else if (opcode == ModelDetail::TableOpcode::IntInReif)
                    opcode = ModelDetail::TableOpcode::IntInImp;
            }
            if (Access::literal(*reify)) {
                flags |= Access::literal(*reify) == 2 ? 8 : 4;
                control = 0;
            } else {
                control = Access::control(*reify);
            }
        }
        // Payload keys cannot tell zero-arity tables apart, so one records
        // its truth value instead.
        if (!member_kind && !domain_kind && variables.empty()) {
            const Model::IntRelation truth = Model::IntExpr(0) == Model::IntExpr(tuples->tuples() > 0 ? 0 : 1);
            if (reify)
                Gecode::rel(model, truth, *reify, ipl);
            else
                Gecode::rel(model, truth, ipl);
            return;
        }
        if (!presences.empty())
            flags |= 1;
        const std::size_t tuple_count =
            member_kind ? 0U : static_cast<std::size_t>(tuples->tuples()) * (domain_kind ? 2U : variables.size());
        // Lowering finalizes a posted table as the user finalized it.
        const ExtensionalPropKind representation = member_kind || domain_kind ? EPK_AUTO : tuples->representation();
        ModelDetail::StoreEdit edit(s, where);
        auto& lookups = edit.family(s.lookups);
        const std::uint32_t variable_first = edit.reserve(lookups.variables, variables.size());
        for (auto id : variables)
            lookups.variables.push_back(ModelDetail::handle_index(id));
        const std::uint32_t presence_first = edit.reserve(lookups.table_presences, presences.size());
        for (auto id : presences)
            lookups.table_presences.push_back(ModelDetail::handle_index(id));
        const std::uint32_t tuple_first = edit.reserve(lookups.tuples, tuple_count);
        if (!member_kind)
            for (int r = 0; r < tuples->tuples(); r++)
                for (int c = 0; c < tuples->arity(); c++)
                    lookups.tuples.push_back((*tuples)[r][c]);
        const std::uint32_t record = edit.reserve(lookups.tables, 1);
        lookups.tables.push_back({variable_first,
                                  static_cast<std::uint32_t>(variables.size()),
                                  tuple_first,
                                  static_cast<std::uint32_t>(tuple_count),
                                  presence_first,
                                  member_kind ? ModelDetail::handle_index(value) : 0U,
                                  (reify && !(flags & 12)) ? ModelDetail::handle_index(control) : 0U,
                                  opcode,
                                  kind,
                                  mode,
                                  flags,
                                  static_cast<unsigned char>(ipl),
                                  static_cast<unsigned char>(representation),
                                  {0, 0}});
        (void)edit.append_operation(ModelDetail::OperationKind::Table, record);
        // Roots post the caller's tuple set.
        if (!member_kind && !domain_kind)
            s.payload_cache->add(lookups, lookups.tables[record], *tuples);
        edit.commit();
    }

    namespace {
        template <class Handles>
        ModelDetail::Pool<std::uint64_t>
        table_ids(const Handles& a) {
            ModelDetail::Pool<std::uint64_t> r;
            r.reserve(a.size());
            for (auto x : a)
                r.push_back(x.id());
            return r;
        }
        ModelDetail::Pool<std::uint64_t>
        table_ids(const Model::IntExprArgs& a, const char* where) {
            return table_ids(ModelDetail::IntIdentity::extract(a, where));
        }
        ModelDetail::Pool<std::uint64_t>
        table_ids(const Model::BoolExprArgs& a, const char* where) {
            return table_ids(ModelDetail::BoolIdentity::extract(a, where));
        }
        /// Record a table or member constraint over optional \a x that is
        /// implied by \a guard.
        template <class OptionalArgs>
        void
        record_optional_table(Model& m, ModelDetail::TableOpcode opcode, ModelTableKind kind, const OptionalArgs& x,
                              const TupleSet* t, std::uint64_t selected, Model::BoolExpr guard, IntPropLevel p,
                              const char* where) {
            const Model::Reify r = imp(std::move(guard));
            const auto split = ModelDetail::parallel_presence(x, where);
            ModelDetail::TableRecorder::record(m, opcode, kind, ModelDetail::view(table_ids(split.values)),
                                               ModelDetail::view(table_ids(split.presences)), t, selected, &r, p,
                                               where);
        }
    } // namespace
    void
    extensional(Model& m, const Model::IntExprArgs& x, const TupleSet& t, IntPropLevel p) {
        const char* where = "extensional(Model)";
        ModelDetail::TableRecorder::record(m, ModelDetail::TableOpcode::TableInt, ModelTableKind::IntegerTable,
                                           ModelDetail::view(table_ids(x, where)), {}, &t, 0, nullptr, p, where);
    }
    void
    extensional(Model& m, const Model::IntExprArgs& x, const TupleSet& t, Model::Reify r, IntPropLevel p) {
        const char* where = "extensional(Model)";
        ModelDetail::TableRecorder::record(m, ModelDetail::TableOpcode::TableIntReif, ModelTableKind::IntegerTable,
                                           ModelDetail::view(table_ids(x, where)), {}, &t, 0, &r, p, where);
    }
    void
    extensional(Model& m, const Model::BoolExprArgs& x, const TupleSet& t, IntPropLevel p) {
        const char* where = "extensional(Model,bool)";
        ModelDetail::TableRecorder::record(m, ModelDetail::TableOpcode::TableBool, ModelTableKind::BooleanTable,
                                           ModelDetail::view(table_ids(x, where)), {}, &t, 0, nullptr, p, where);
    }
    void
    extensional(Model& m, const Model::BoolExprArgs& x, const TupleSet& t, Model::Reify r, IntPropLevel p) {
        const char* where = "extensional(Model,bool)";
        ModelDetail::TableRecorder::record(m, ModelDetail::TableOpcode::TableBoolReif, ModelTableKind::BooleanTable,
                                           ModelDetail::view(table_ids(x, where)), {}, &t, 0, &r, p, where);
    }
    void
    member(Model& m, const Model::IntExprArgs& x, const Model::IntExpr& y, IntPropLevel p) {
        const char* where = "member(Model)";
        ModelDetail::TableRecorder::record(m, ModelDetail::TableOpcode::MemberInt, ModelTableKind::IntegerMember,
                                           ModelDetail::view(table_ids(x, where)), {}, nullptr,
                                           ModelDetail::IntIdentity::extract(y, where).id(), nullptr, p, where);
    }
    void
    member(Model& m, const Model::IntExprArgs& x, const Model::IntExpr& y, Model::Reify r, IntPropLevel p) {
        const char* where = "member(Model)";
        ModelDetail::TableRecorder::record(m, ModelDetail::TableOpcode::MemberIntReif, ModelTableKind::IntegerMember,
                                           ModelDetail::view(table_ids(x, where)), {}, nullptr,
                                           ModelDetail::IntIdentity::extract(y, where).id(), &r, p, where);
    }
    void
    member(Model& m, const Model::BoolExprArgs& x, Model::BoolExpr y, IntPropLevel p) {
        const char* where = "member(Model,bool)";
        ModelDetail::TableRecorder::record(m, ModelDetail::TableOpcode::MemberBool, ModelTableKind::BooleanMember,
                                           ModelDetail::view(table_ids(x, where)), {}, nullptr,
                                           ModelDetail::BoolIdentity::require(std::move(y), where).id(), nullptr, p,
                                           where);
    }
    void
    member(Model& m, const Model::BoolExprArgs& x, Model::BoolExpr y, Model::Reify r, IntPropLevel p) {
        const char* where = "member(Model,bool)";
        ModelDetail::TableRecorder::record(m, ModelDetail::TableOpcode::MemberBoolReif, ModelTableKind::BooleanMember,
                                           ModelDetail::view(table_ids(x, where)), {}, nullptr,
                                           ModelDetail::BoolIdentity::require(std::move(y), where).id(), &r, p, where);
    }
    void
    dom(Model& m, Model::IntExpr x, const IntSet& d, IntPropLevel p) {
        const char* where = "dom(Model)";
        ModelDetail::TableRecorder::domain(m, ModelDetail::TableOpcode::IntIn,
                                           ModelDetail::IntIdentity::require(std::move(x), where), d, nullptr, p,
                                           where);
    }
    void
    dom(Model& m, Model::IntExpr x, const IntSet& d, Model::Reify r, IntPropLevel p) {
        const char* where = "dom(Model)";
        ModelDetail::TableRecorder::domain(m, ModelDetail::TableOpcode::IntInReif,
                                           ModelDetail::IntIdentity::require(std::move(x), where), d, &r, p, where);
    }

    void
    extensional(Model& m, const Model::OptionalIntExprArgs& x, const TupleSet& t, Model::BoolExpr guard,
                IntPropLevel p) {
        record_optional_table(m, ModelDetail::TableOpcode::TableIntImp, ModelTableKind::IntegerTable, x, &t, 0,
                              std::move(guard), p, "extensional(Model,optional)");
    }
    void
    extensional(Model& m, const Model::OptionalBoolExprArgs& x, const TupleSet& t, Model::BoolExpr guard,
                IntPropLevel p) {
        record_optional_table(m, ModelDetail::TableOpcode::TableBoolImp, ModelTableKind::BooleanTable, x, &t, 0,
                              std::move(guard), p, "extensional(Model,optional bool)");
    }
    void
    member(Model& m, const Model::OptionalIntExprArgs& x, const Model::IntExpr& selected, Model::BoolExpr guard,
           IntPropLevel p) {
        const char* where = "member(Model,optional)";
        record_optional_table(m, ModelDetail::TableOpcode::MemberInt, ModelTableKind::IntegerMember, x, nullptr,
                              ModelDetail::IntIdentity::extract(selected, where).id(), std::move(guard), p, where);
    }
    void
    member(Model& m, const Model::OptionalBoolExprArgs& x, const Model::BoolExpr& selected, Model::BoolExpr guard,
           IntPropLevel p) {
        const char* where = "member(Model,optional bool)";
        record_optional_table(m, ModelDetail::TableOpcode::MemberBool, ModelTableKind::BooleanMember, x, nullptr,
                              ModelDetail::BoolIdentity::extract(selected, where).id(), std::move(guard), p, where);
    }

} // namespace Gecode

// STATISTICS: model-any
