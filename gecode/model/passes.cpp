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
#include <gecode/model/passes-internal.hpp>
#include <gecode/model/record-families.hpp>

#include <cassert>
#include <memory>

namespace Gecode {
    namespace {
        using ModelDetail::Access;
        using ModelDetail::PassSettings;

        /// Apply \a edit to a private copy of the pass settings of \a options.
        void
        edit_settings(ModelCompileOptions& options, const std::function<void(PassSettings&)>& edit) {
            auto settings = Access::passes(options) ? std::make_shared<PassSettings>(*Access::passes(options))
                                                    : std::make_shared<PassSettings>();
            edit(*settings);
            Access::passes(options) = std::move(settings);
        }
    } // namespace

    void
    model_set_distinct_clique_min_size(ModelCompileOptions& options, unsigned int size) {
        if (size < 2)
            throw ModelInvalidArgument("model_set_distinct_clique_min_size: size must be at least 2");
        edit_settings(options, [&](PassSettings& settings) { settings.distinct_clique.min_size = size; });
    }

    void
    model_dump_pass(ModelCompileOptions& options, const std::string& key, std::ostream& out) {
        if (key.empty())
            throw ModelInvalidArgument("model_dump_pass: empty key");
        edit_settings(options, [&](PassSettings& settings) {
            settings.dump_key = key;
            settings.dump_out = &out;
        });
    }

    void
    ModelDetail::compose_pass_map(HandleMap& handles, std::unique_ptr<HandleMap::LocalMap> step) {
        const auto absent = HandleMap::LocalMap::absent;
        assert(step->total_count() == step->indexes.size());
        if (handles.local) {
            HandleMap::LocalMap& map = *handles.local;
            std::size_t old_first = 0, step_first = 0;
            for (std::size_t family = 0; family < family_count; ++family) {
                for (std::size_t i = 0; i < map.counts[family]; ++i) {
                    auto& index = map.indexes[old_first + i];
                    index =
                        index != absent && index < step->counts[family] ? step->indexes[step_first + index] : absent;
                }
                old_first += map.counts[family];
                step_first += step->counts[family];
            }
            return;
        }
        bool identity = true;
        std::size_t first = 0;
        for (std::uint32_t count : step->counts) {
            for (std::size_t i = 0; i < count; ++i)
                identity &= step->indexes[first + i] == i;
            first += count;
        }
        if (!identity)
            handles.local = std::move(step);
    }

    std::uint32_t
    ModelDetail::pass_local_index(const HandleMap* handles, ModelVariableType type, std::uint32_t index) {
        if (!handles || !handles->local)
            return index;
        const std::uint32_t mapped = handles->local->lowered(type, index);
        if (mapped == HandleMap::LocalMap::absent)
            throw ModelInvalidState("Model::compile: removed consumer identity");
        return mapped;
    }

    void
    ModelDetail::align_pass_retention(Store& s) {
        for_each_family([&s]<class F>(std::type_identity<F>) {
            if (auto& retained = F::retained(s))
                retained->resize(F::count(s), false);
        });
    }

} // namespace Gecode

// STATISTICS: model-any
