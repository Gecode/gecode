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
#include <gecode/model.hh>
#include <gecode/model/model-internal.hpp>

#include <string>
#include <vector>

namespace Gecode {

    using ModelDetail::Access;

    std::size_t
    CompiledModel::int_var_count() const noexcept {
        return _store ? _store->int_domains.size() : 0;
    }

    std::size_t
    CompiledModel::bool_var_count() const noexcept {
        return _store ? _store->bool_domains.size() : 0;
    }

#ifdef GECODE_HAS_SET_VARS
    std::size_t
    CompiledModel::set_var_count() const noexcept {
        return _store && _store->sets ? _store->sets->domains.size() : 0;
    }
#endif

    std::size_t
    CompiledModel::operation_count() const noexcept {
        return _store ? _store->operations.size() : 0;
    }

#ifdef GECODE_HAS_FLOAT_VARS
    std::size_t
    CompiledModel::float_var_count() const noexcept {
        return _store && _store->floats ? _store->floats->domains.size() : 0;
    }
#endif

    bool
    CompiledModel::has_objective() const noexcept {
        return _store && _store->objective.declared();
    }

    Sense
    CompiledModel::objective_sense() const {
        if (!has_objective())
            throw ModelInvalidState("CompiledModel::objective_sense: no objective");
        if (_store->objective.kind == ModelDetail::ObjectiveKind::Custom)
            throw ModelInvalidState("CompiledModel::objective_sense: custom objective has no scalar direction");
        return _store->objective.sense;
    }

    namespace {

        /// Builds the variable groups of a compiled store, listing each
        /// variable at most once per group.
        struct GroupLister {
            std::vector<ModelVariableGroup>& result;
            std::shared_ptr<const ModelDetail::HandleMap> handles;
            /// The generation of the last group that listed each variable.
            ModelDetail::FamilyArray<ModelDetail::Pool<std::uint32_t>> seen;
            std::uint32_t generation = 0;
            ModelDetail::FamilyArray<std::size_t> group_indexes{};

            void
            append(std::string name, ModelVariableType type, ModelVariableGroupSource source,
                   std::span<const std::uint32_t> variables) {
                ++generation;
                ModelVariableGroup group{std::move(name), type, source, {}};
                group.variables.reserve(variables.size());
                const std::size_t family = ModelDetail::family_index(type);
                if (family < ModelDetail::family_count) {
                    if (handles) {
                        Access::readback_owner(group) = handles;
                        Access::readback_index(group) = group_indexes[family];
                    }
                    ++group_indexes[family];
                    ModelDetail::Pool<std::uint32_t>& family_seen = seen[family];
                    for (std::uint32_t x : variables)
                        if (x < family_seen.size() && family_seen[x] != generation) {
                            family_seen[x] = generation;
                            group.variables.push_back(x);
                        }
                }
                result.push_back(std::move(group));
            }

            template <class Branch>
            void
            append_branches(const char* prefix, ModelVariableType type, const ModelDetail::Pool<Branch>& branches,
                            const ModelDetail::Pool<std::uint32_t>& variables) {
                for (std::size_t i = 0; i < branches.size(); i++)
                    append(prefix + std::to_string(i), type, ModelVariableGroupSource::Branch,
                           {variables.data() + branches[i].first, branches[i].count});
            }
        };

    } // namespace

    std::vector<ModelVariableGroup>
    CompiledModel::variable_groups() const {
        std::vector<ModelVariableGroup> result;
        if (!_store || (!_store->variable_metadata && _store->int_branches.empty() && _store->bool_branches.empty()
#ifdef GECODE_HAS_FLOAT_VARS
                        && (!_store->floats || _store->floats->branches.empty())
#endif
#ifdef GECODE_HAS_SET_VARS
                        && (!_store->sets || _store->sets->branches.empty())
#endif
                            ))
            return result;
        // Compilation lists the groups before it attaches the descriptor, and
        // its handle map caches them without an owner.
        GroupLister lister{result, _runtime ? _runtime->handles : nullptr};
        ModelDetail::for_each_family([&lister, this]<class F>(std::type_identity<F>) {
            lister.seen[ModelDetail::family_index<F>()].assign(F::count(*_store), 0);
        });
        if (_store->variable_metadata)
            for (const auto& group : _store->variable_metadata->groups)
                lister.append(group.name, group.type, ModelVariableGroupSource::Explicit,
                              {group.variables.data(), group.variables.size()});
        lister.append_branches("branch-int-", ModelVariableType::Integer, _store->int_branches,
                               _store->int_branch_variables);
        lister.append_branches("branch-bool-", ModelVariableType::Boolean, _store->bool_branches,
                               _store->bool_branch_variables);
#ifdef GECODE_HAS_FLOAT_VARS
        if (_store->floats)
            lister.append_branches("branch-float-", ModelVariableType::Float, _store->floats->branches,
                                   _store->floats->branch_variables);
#endif
#ifdef GECODE_HAS_SET_VARS
        if (_store->sets)
            lister.append_branches("branch-set-", ModelVariableType::Set, _store->sets->branches,
                                   _store->sets->branch_variables);
#endif
        return result;
    }

    ModelVariableGroup
    CompiledModel::variable_group(const std::string& name) const {
        if (_store && _store->variable_metadata) {
            // Preserve declaration order when different families share a name.
            ModelDetail::FamilyArray<std::size_t> next{};
            for (const auto& declaration : _store->variable_metadata->groups) {
                const auto family = ModelDetail::family_index(declaration.type);
                const auto index = next[family]++;
                if (declaration.name == name) {
                    auto group = _runtime->handles->groups[family][index].group;
                    Access::readback_owner(group) = _runtime->handles;
                    Access::readback_index(group) = index;
                    return group;
                }
            }
        }
        throw ModelInvalidArgument("CompiledModel::variable_group: no group named '" + name + "'");
    }

    std::span<const ModelIntDomain>
    CompiledModel::int_domains() const noexcept {
        return _store ? std::span<const ModelIntDomain>(_store->int_domains.data(), _store->int_domains.size())
                      : std::span<const ModelIntDomain>();
    }

    std::span<const ModelBoolDomain>
    CompiledModel::bool_domains() const noexcept {
        return _store ? std::span<const ModelBoolDomain>(_store->bool_domains.data(), _store->bool_domains.size())
                      : std::span<const ModelBoolDomain>();
    }

} // namespace Gecode

// STATISTICS: model-any
