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

/*
 * Compile pipeline tests: the preset levels, named pass selection and
 * overrides, the derived pipeline order, and the compile-time contracts
 * shared by every level.
 */

#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/model/passes.hh>
#include <gecode/minimodel.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <cstdint>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::check;
    using ModelSupport::draws_no_origin;
    using ModelSupport::Inspector;
    using ModelSupport::solution_count;

    class BasicLevels : public Test::Base {
    public:
        BasicLevels() : Test::Base("Model::Compile::Pipeline::Levels") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(2, 0, 2);
            rel(model, x[0] != x[1]);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel basic = model.compile();
            CompiledModel direct = model.compile(ModelCompileLevel::Direct);
            CompiledModel advanced = model.compile(ModelCompileLevel::Advanced);
            CompiledModel full = model.compile(ModelCompileLevel::Full);
            const auto names = basic.pass_names();
            const auto direct_names = direct.pass_names();
            const auto advanced_names = advanced.pass_names();
            return basic.level() == ModelCompileLevel::Basic &&
                   std::ranges::find(names, "normalization") != names.end() &&
                   std::ranges::find(names, "aliasing") != names.end() &&
                   std::ranges::find(names, "liveness") != names.end() &&
                   std::ranges::find(names, "cse") == names.end() && direct.level() == ModelCompileLevel::Direct &&
                   std::ranges::find(direct_names, "normalization") == direct_names.end() &&
                   advanced.level() == ModelCompileLevel::Advanced &&
                   std::ranges::find(advanced_names, "cse") != advanced_names.end() &&
                   full.level() == ModelCompileLevel::Full && direct.operation_count() == 2 &&
                   basic.report().input_operations == 2;
        }
    } basic_levels;

    class CompileIdentity : public Test::Base {
    public:
        CompileIdentity() : Test::Base("Model::Compile::Pipeline::IdentityPreservingCopies") {}
        bool
        run() override {
            Gecode::Model model;
            const auto x = model.int_var(-2, 2);
            // Expression legalization adds auxiliaries to the compile copy.
            rel(model, abs(Gecode::Model::IntExpr(x) - 1) == 3);
            const auto identity = Inspector::identity(model);
            std::vector<CompiledModel> artifacts;
            const bool draws_none = draws_no_origin([&]() {
                artifacts.clear();
                for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced})
                    artifacts.push_back(model.compile(level));
            });
            // Compiling draws no identity and leaves the model its own.
            if (!draws_none || Inspector::identity(model) != identity)
                return false;
            for (const auto& artifact : artifacts) {
                auto root = artifact.root();
                if (root->status() == SS_FAILED || root->var(x).val() != -2)
                    return false;
            }
            // A variable added after compiling is unknown to earlier artifacts.
            const auto late = model.int_var(0, 0);
            for (const auto& artifact : artifacts)
                try {
                    (void)artifact.root()->var(late);
                    return false;
                } catch (const ModelInvalidHandle& error) {
                    // The handle aliases an auxiliary unless its identity is checked.
                    if (!std::string(error.what()).contains("integer handle was issued after the model was compiled"))
                        return false;
                }
            return model.compile().root()->var(late).val() == 0;
        }
    } compile_identity;

    /**
     * Every level keeps each open-list length as the variable of its list,
     * including an unused length and one equal to another variable, and a
     * root narrows a length that compilation bounded.
     */
    class CompileOpenListLength : public Test::Base {
    public:
        CompileOpenListLength() : Test::Base("Model::Compile::OpenListLength") {}
        bool
        run() override {
            Gecode::Model model;
            const OpenIntRefList unused = model.open_int_list(IntSet(0, 1), 4);
            const OpenIntRefList bounded = model.open_int_list(IntSet(0, 3), 3);
            const IntRef other = model.int_var(0, 3);
            rel(model, other == bounded.length());
            rel(model, bounded.length() >= 2);
            distinct(model, bounded);
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full}) {
                const std::unique_ptr<ModelSpace> root = model.compile(level).root();
                if (root->status() == SS_FAILED)
                    return false;
                const OpenIntVarList lists[] = {root->var(unused), root->var(bounded)};
                if (root->var(unused.length()).varimp() != lists[0].length().varimp() ||
                    root->var(bounded.length()).varimp() != lists[1].length().varimp() ||
                    lists[0].length().min() != 0 || lists[0].length().max() != 4 || lists[1].known_length() < 2 ||
                    root->var(other).min() != 2)
                    return false;
            }
            return true;
        }
    } compile_open_list_length;

    /// The passes that some preset enables and O0 leaves out
    const char* const preset_optional_passes[] = {
        "normalization", "aliasing",   "liveness",        "implication-chain",
        "cse",           "auto-table", "distinct-clique", "lifted-cumulative"};

    /// Return the pipeline of preset \a level
    std::vector<std::string>
    preset_pipeline(ModelCompileLevel level) {
        ModelCompileOptions options;
        options.level = level;
        return model_compile_pipeline(options);
    }
    /// Return whether \a names contains \a name
    bool
    contains(const std::vector<std::string>& names, std::string_view name) {
        return std::ranges::find(names, name) != names.end();
    }
    /// Return the position of \a name in \a names, or its size when absent
    std::size_t
    position(const std::vector<std::string>& names, std::string_view name) {
        return static_cast<std::size_t>(std::ranges::find(names, name) - names.begin());
    }
    /// Return \a pipeline with \a added, in O3 order, or nothing when some
    /// name is not in the O3 pipeline
    std::vector<std::string>
    with_passes(std::vector<std::string> pipeline, std::initializer_list<const char*> added) {
        for (const char* name : added)
            pipeline.emplace_back(name);
        std::vector<std::string> ordered;
        for (const auto& name : preset_pipeline(ModelCompileLevel::Full))
            if (contains(pipeline, name))
                ordered.push_back(name);
        return ordered.size() == pipeline.size() ? ordered : std::vector<std::string>();
    }
    /// Return whether resolving the pipeline of \a options fails with a
    /// message containing \a text
    bool
    rejects(const ModelCompileOptions& options, const std::string& text) {
        try {
            (void)model_compile_pipeline(options);
            return false;
        } catch (const ModelInvalidArgument& error) {
            return std::string(error.what()).contains(text);
        }
    }

    class PresetPipelines : public Test::Base {
    public:
        PresetPipelines() : Test::Base("Model::Compile::Pipeline::PresetPipelines", TestTags::check()) {}
        bool
        run() override {
            const auto direct = preset_pipeline(ModelCompileLevel::Direct);
            std::vector<std::string> derived;
            for (const auto& name : preset_pipeline(ModelCompileLevel::Full))
                if (std::ranges::find(preset_optional_passes, name) == std::end(preset_optional_passes))
                    derived.push_back(name);
            if (!check(direct == derived, "O0 is O3 without the preset optional passes"))
                return false;
            const auto basic = with_passes(direct, {"normalization", "aliasing", "liveness"});
            const auto advanced = with_passes(basic, {"implication-chain", "cse"});
            const auto full = with_passes(advanced, {"auto-table", "distinct-clique", "lifted-cumulative"});
            if (!check(full == preset_pipeline(ModelCompileLevel::Full), "the listed preset passes cover O3"))
                return false;
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                            ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
                ModelCompileOptions preset;
                preset.level = level;
                const auto pipeline = model_compile_pipeline(preset);
                const auto& expected = level == ModelCompileLevel::Direct     ? direct
                                       : level == ModelCompileLevel::Basic    ? basic
                                       : level == ModelCompileLevel::Advanced ? advanced
                                                                              : full;
                const bool at_least_o2 = level == ModelCompileLevel::Advanced || level == ModelCompileLevel::Full;
                if (!check(pipeline == expected, "each preset selects its listed passes") ||
                    !check(Gecode::Model().compile(preset).pass_names() == pipeline,
                           "a preset artifact reports its pipeline") ||
                    !check(contains(pipeline, "auto-table") == (level == ModelCompileLevel::Full),
                           "only O3 runs auto-table") ||
                    !check(contains(pipeline, "cse") == at_least_o2, "O2 and O3 run cse"))
                    return false;
                for (const char* legalizer : {"optional-cumulatives-legalization", "alternative-span-legalization",
                                              "packing-legalization", "array-update-legalization"})
                    if (!check(contains(pipeline, legalizer), "every preset runs the mandatory legalizers"))
                        return false;
            }
            return true;
        }
    } preset_pipelines;

    class PipelineSelection : public Test::Base {
    public:
        PipelineSelection() : Test::Base("Model::Compile::Pipeline::Selection") {}
        bool
        run() override {
            ModelCompileOptions selected;
            selected.level = ModelCompileLevel::Direct;
            selected.enable_passes = {"cse", "liveness"};
            const auto selected_names = model_compile_pipeline(selected);
            // cse needs normalization, so enabling cse selects it too.
            if (!check(selected_names == with_passes(preset_pipeline(ModelCompileLevel::Direct),
                                                     {"normalization", "liveness", "cse"}),
                       "named passes and their dependencies join the O0 pipeline"))
                return false;
            Gecode::Model model;
            auto x = model.int_vars(2, 0, 2);
            (void)model.int_aux(0, 2);
            rel(model, x[0] + x[1] <= 2);
            rel(model, x[1] + x[0] <= 2);
            branch(model, {x[0]}, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel compiled = std::move(model).compile(selected);
            return check(compiled.level() == ModelCompileLevel::Direct, "the level stays Direct") &&
                   check(compiled.pass_names() == selected_names, "the artifact reports the selected passes") &&
                   check(compiled.report().common_operations == 1, "cse merges the duplicate") &&
                   check(compiled.report().dead_variables == 1, "liveness removes the auxiliary");
        }
    } pipeline_selection;

    class PipelineOrdering : public Test::Base {
    public:
        PipelineOrdering() : Test::Base("Model::Compile::Pipeline::Ordering") {}
        bool
        run() override {
            ModelCompileOptions forward, backward;
            forward.enable_passes = {"cse", "liveness", "auto-table"};
            backward.enable_passes = {"auto-table", "liveness", "cse"};
            if (!check(model_compile_pipeline(forward) == model_compile_pipeline(backward),
                       "the enable order does not change the pipeline"))
                return false;
            const auto full = preset_pipeline(ModelCompileLevel::Full);
            const auto aliasing = position(full, "aliasing");
            const auto liveness = position(full, "liveness");
            const auto auto_table = position(full, "auto-table");
            const auto implication_chain = position(full, "implication-chain");
            return check(aliasing < liveness, "aliasing runs before liveness chooses representatives") &&
                   check(auto_table < position(full, "normalization") && auto_table < aliasing && auto_table < liveness,
                         "auto-table sees the components before the basic passes") &&
                   check(position(full, "lowering-preparation") == full.size() - 1, "lowering preparation runs last") &&
                   check(position(full, "boolean-legalization") < implication_chain &&
                             implication_chain < position(full, "bool2int-to-channel"),
                         "implication chains see legal Boolean records before bool2int channels");
        }
    } pipeline_ordering;

    class PipelineOverrides : public Test::Base {
    public:
        PipelineOverrides() : Test::Base("Model::Compile::Pipeline::Overrides") {}
        bool
        run() override {
            for (ModelCompileLevel level : {ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
                ModelCompileOptions preset;
                preset.level = level;
                preset.disable_passes = {"cse"};
                if (!check(!contains(model_compile_pipeline(preset), "cse"), "a disable removes a preset pass"))
                    return false;
            }
            ModelCompileOptions without_cse;
            without_cse.level = ModelCompileLevel::Full;
            without_cse.disable_passes = {"cse"};
            Gecode::Model duplicate;
            auto y = duplicate.int_vars(2, 0, 2);
            rel(duplicate, y[0] + y[1] <= 2);
            rel(duplicate, y[1] + y[0] <= 2);
            branch(duplicate, y, INT_VAR_NONE(), INT_VAL_MIN());
            const CompiledModel retained = duplicate.compile(without_cse);
            return check(retained.report().common_operations == 0 && retained.operation_count() == 3,
                         "without cse both copies stay") &&
                   check(!contains(retained.pass_names(), "cse"), "the artifact omits the disabled pass");
        }
    } pipeline_overrides;

    class RequiredPasses : public Test::Base {
    public:
        RequiredPasses() : Test::Base("Model::Compile::Pipeline::RequiredPasses") {}
        bool
        run() override {
            for (const char* name :
                 {"optional-cumulatives-legalization", "alternative-span-legalization", "array-update-legalization"}) {
                ModelCompileOptions mandatory;
                mandatory.level = ModelCompileLevel::Direct;
                mandatory.disable_passes = {name};
                if (!check(rejects(mandatory, std::string("mandatory pass '") + name + "' cannot be disabled"),
                           "a mandatory legalizer cannot be disabled at O0"))
                    return false;
            }
            for (const char* name :
                 {"graph-legalization", "sort-by-legalization", "expression-legalization", "lowering-preparation"}) {
                ModelCompileOptions mandatory;
                mandatory.disable_passes = {name};
                const std::string message = std::string("mandatory pass '") + name + "' cannot be disabled";
                if (!check(rejects(mandatory, message), "a mandatory pass cannot be disabled"))
                    return false;
                try {
                    (void)Gecode::Model().compile(mandatory);
                    return false;
                } catch (const ModelInvalidArgument& error) {
                    if (!check(std::string(error.what()).contains(message), "compiling reports the same error"))
                        return false;
                }
            }
            return true;
        }
    } required_passes;

    class InvalidPipelineOptions : public Test::Base {
    public:
        InvalidPipelineOptions() : Test::Base("Model::Compile::Pipeline::InvalidOptions") {}
        bool
        run() override {
            ModelCompileOptions unknown;
            unknown.enable_passes = {"unknown"};
            ModelCompileOptions conflict;
            conflict.enable_passes = {"cse"};
            conflict.disable_passes = {"cse"};
            ModelCompileOptions dependency;
            dependency.enable_passes = {"cse"};
            dependency.disable_passes = {"normalization"};
            ModelCompileOptions obsolete;
            obsolete.enable_passes = {"lowering"};
            for (const char* removed : {"boolean-context-lowering", "cardinality-inclusion", "linear-dominance",
                                        "structural-integer-element", "possible-window-scheduling"}) {
                const std::string message = std::string("unknown built-in pass '") + removed + "'";
                ModelCompileOptions enabled, disabled;
                enabled.enable_passes = {removed};
                disabled.disable_passes = {removed};
                if (!check(rejects(enabled, message) && rejects(disabled, message), "a removed pass is unknown"))
                    return false;
                ModelCompileOptions placed;
                try {
                    model_add_pass(placed, "test/removed-anchor", ModelPassPlacement::after(removed),
                                   [](ModelPassContext&) {});
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    model_replace_pass(placed, removed, [](ModelPassContext&) {});
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
            }
            return check(rejects(unknown, "unknown built-in pass 'unknown'"), "an unknown name is rejected") &&
                   check(rejects(conflict, "both enabled and disabled"), "a pass cannot be enabled and disabled") &&
                   check(rejects(dependency, "requires disabled pass 'normalization'"),
                         "a pass cannot lose its dependency") &&
                   check(rejects(obsolete, "unknown built-in pass 'lowering'"), "lowering is not a pass");
        }
    } invalid_pipeline_options;

    class LevelEquivalence : public Test::Base {
        /// Return the values of a[0] over all solutions of \a artifact, or
        /// nothing when a solution has a[0] != a[1]
        static std::vector<int>
        aliased_values(const CompiledModel& artifact, IntRef first, IntRef second) {
            DFS<ModelSpace> search(artifact.root().get());
            std::vector<int> values;
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                if (solution->var(first).val() != solution->var(second).val())
                    return {};
                values.push_back(solution->var(first).val());
            }
            return values;
        }

    public:
        LevelEquivalence() : Test::Base("Model::Compile::Pipeline::LevelEquivalence") {}
        bool
        run() override {
            // Aliasing removes the equality before liveness chooses representatives.
            // The output and branch must keep that representative, not the dead var.
            Gecode::Model aliases;
            auto a = aliases.int_vars(2, 0, 2);
            (void)aliases.int_aux(0, 2);
            rel(aliases, a[0] == a[1]);
            output(aliases, a[0]);
            branch(aliases, {a[0]}, INT_VAR_NONE(), INT_VAL_MIN());
            ModelCompileOptions alias_options;
            const auto merged = aliases.compile(alias_options);
            alias_options.disable_passes = {"aliasing"};
            const auto unmerged = aliases.compile(alias_options);
            if (!check(merged.report().aliases == 1 && unmerged.report().aliases == 0, "only aliasing merges") ||
                !check(merged.int_var_count() == 1 && unmerged.int_var_count() == 2,
                       "the merged equality leaves one variable") ||
                !check(merged.report().dead_variables == 1 && unmerged.report().dead_variables == 1,
                       "liveness removes the auxiliary either way"))
                return false;
            for (const auto* artifact : {&merged, &unmerged})
                if (!check(aliased_values(*artifact, a[0], a[1]) == std::vector<int>({0, 1, 2}),
                           "both artifacts keep the aliased solutions"))
                    return false;

            Gecode::Model semantic;
            auto z = semantic.int_vars(2, 0, 2);
            rel(semantic, z[0] + z[1] >= 1);
            rel(semantic, z[1] + z[0] >= 1);
            minimize(semantic, z[0] + z[1]);
            branch(semantic, z, INT_VAR_NONE(), INT_VAL_MIN());
            SpaceStatus expected_status = SS_FAILED;
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                            ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
                CompiledModel artifact = semantic.compile(level);
                std::unique_ptr<ModelSpace> root = artifact.root();
                const SpaceStatus status = root->status();
                if (!artifact.has_objective() || artifact.objective_sense() != Sense::Minimize || status == SS_FAILED ||
                    (level != ModelCompileLevel::Direct && status != expected_status))
                    return false;
                expected_status = status;
                BAB<ModelSpace> optimization(root.get());
                int optimum = -1;
                while (std::unique_ptr<ModelSpace> solution{optimization.next()})
                    optimum = solution->objective_value();
                if (!check(solution_count(artifact) == 8 && optimum == 1, "every level keeps solutions and optimum"))
                    return false;
            }
            return true;
        }
    } level_equivalence;

    class VariableGroups : public Test::Base {
    public:
        VariableGroups() : Test::Base("Model::Compile::Pipeline::VariableGroups") {}
        bool
        run() override {
            Gecode::Model model;
            std::vector<IntRef> integers = {model.int_var(4, 4), model.int_var(4, 4), model.int_var(7, 7)};
            auto boolean = model.bool_var(1, 1);
            rel(model, integers[0] == integers[1]);
            variable_group(model, "integers", {{integers[1], integers[0], integers[1], integers[2]}});
            variable_group(model, "boolean", {{}, std::vector<BoolRef>{boolean}});
            variable_group(model, "empty", {});
#ifdef GECODE_HAS_SET_VARS
            auto set = model.set_var(IntSet(2, 2), IntSet(2, 2), 1, 1);
            ModelDependencies set_group;
            set_group.sets = std::vector<SetRef>{set};
            variable_group(model, "set", set_group);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            auto floating = model.float_var(3.0, 3.0);
            ModelDependencies float_group;
            float_group.floats = std::vector<FloatRef>{floating};
            variable_group(model, "float", float_group);
#endif
            for (unsigned int level = 0; level < 4; level++) {
                const CompiledModel compiled = model.compile(static_cast<ModelCompileLevel>(level));
                const auto groups = compiled.variable_groups();
                const std::size_t expected = 3U
#ifdef GECODE_HAS_SET_VARS
                                             + 1U
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                                             + 1U
#endif
                    ;
                if (groups.size() != expected || groups[0].name != "integers" ||
                    groups[0].type != ModelVariableType::Integer ||
                    groups[0].source != ModelVariableGroupSource::Explicit ||
                    groups[0].variables.size() != (level == 0 ? 3U : 2U) || groups[1].name != "boolean" ||
                    groups[1].type != ModelVariableType::Boolean || groups[1].variables.size() != 1U ||
                    groups[2].name != "empty" || !groups[2].variables.empty())
                    return false;
                if (level == 0 ? groups[0].variables != std::vector<std::uint32_t>({1, 0, 2})
                               : groups[0].variables != std::vector<std::uint32_t>({0, 1}))
                    return false;
                std::unique_ptr<ModelSpace> root = compiled.root();
                if (!root->var(integers[0]).assigned() || !root->var(integers[1]).assigned() ||
                    root->var(integers[2]).val() != 7 || !root->var(boolean).assigned())
                    return false;
#ifdef GECODE_HAS_SET_VARS
                if (groups[3].type != ModelVariableType::Set || groups[3].variables.size() != 1U ||
                    !root->var(set).assigned())
                    return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                const std::size_t fi = 3U
#ifdef GECODE_HAS_SET_VARS
                                       + 1U
#endif
                    ;
                if (groups[fi].type != ModelVariableType::Float || groups[fi].variables.size() != 1U ||
                    !root->var(floating).assigned())
                    return false;
#endif
            }

            Gecode::Model source;
            auto accepted = source.int_var(4, 4);
            Gecode::Model child(source);
            auto late = source.int_var(5, 5);
            variable_group(child, "accepted", {std::vector<IntRef>{accepted}});
            try {
                variable_group(child, "late", {std::vector<IntRef>{late}});
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            Gecode::Model unrelated;
            try {
                variable_group(child, "unrelated", {std::vector<IntRef>{unrelated.int_var(6, 6)}});
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            if (child.compile().variable_groups()[0].variables.size() != 1U)
                return false;

            Gecode::Model lowered;
            auto lowered_bool = lowered.bool_vars(2, 1, 1);
            auto lowered_int = lowered.int_var(0, 1);
            flatzinc_bool2int(lowered, lowered_bool[0], lowered_int);
            variable_group(lowered, "lowered", {{}, {lowered_bool[1], lowered_bool[0], lowered_bool[1]}});
            const auto lowered_compiled = lowered.compile(ModelCompileLevel::Basic);
            const auto lowered_groups = lowered_compiled.variable_groups();
            if (lowered_groups.size() != 2U || lowered_groups[0].type != ModelVariableType::Boolean ||
                lowered_groups[0].variables != std::vector<std::uint32_t>({1U, 0U}) ||
                lowered_groups[1].type != ModelVariableType::Integer ||
                lowered_groups[1].variables != std::vector<std::uint32_t>({0U}))
                return false;
            if (lowered_compiled.root()->bool_values(lowered_groups[0]) != std::vector<unsigned char>({1U, 1U}))
                return false;

            Gecode::Model auxiliary_group;
            BoolAux auxiliary = auxiliary_group.bool_aux(1, 1);
            IntRef channeled = auxiliary_group.int_var(1, 1);
            flatzinc_bool2int(auxiliary_group, auxiliary, channeled);
            variable_group(auxiliary_group, "auxiliary", {{}, {auxiliary}});
            const auto auxiliary_compiled = auxiliary_group.compile(ModelCompileLevel::Basic);
            bool saw_boolean_group = false;
            for (const auto& group : auxiliary_compiled.variable_groups())
                if (group.type == ModelVariableType::Boolean) {
                    saw_boolean_group = true;
                    try {
                        (void)auxiliary_compiled.root()->bool_values(group);
                        return false;
                    } catch (const ModelInvalidArgument&) {
                        // Expected
                    }
                }
            if (!saw_boolean_group)
                return false;

            Gecode::Model integer_auxiliaries;
            IntAux hidden = integer_auxiliaries.int_aux(2, 2);
            IntAux shown = integer_auxiliaries.int_aux(3, 3);
            (void)integer_auxiliaries.keep(shown);
            variable_group(integer_auxiliaries, "hidden", {{hidden}});
            variable_group(integer_auxiliaries, "shown", {{shown}});
            const auto integer_auxiliary_compiled = integer_auxiliaries.compile();
            const auto integer_auxiliary_root = integer_auxiliary_compiled.root();
            unsigned int integer_auxiliary_groups = 0;
            for (const auto& group : integer_auxiliary_compiled.variable_groups()) {
                if (group.name == "shown") {
                    if (integer_auxiliary_root->int_values(group) != std::vector<int>({3}))
                        return false;
                    ++integer_auxiliary_groups;
                }
                if (group.name == "hidden")
                    try {
                        (void)integer_auxiliary_root->int_values(group);
                        return false;
                    } catch (const ModelInvalidArgument&) {
                        ++integer_auxiliary_groups;
                    }
            }
            if (integer_auxiliary_groups != 2U)
                return false;

            Gecode::Model mixed_families;
            try {
                variable_group(mixed_families, "mixed", {{mixed_families.int_var(0, 1)}, {mixed_families.bool_var()}});
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            if (!mixed_families.compile().variable_groups().empty())
                return false;

            Gecode::Model none;
            const CompiledModel no_group_model = none.compile();
            if (!check(no_group_model.variable_groups().empty(), "a model without groups reports none"))
                return false;
            variable_group(none, "empty", {});
            const CompiledModel empty_group_model = none.compile();
            return check(empty_group_model.variable_groups().size() == 1, "an empty group is still reported");
        }
    } variable_groups;

    class VariableGroupLookup : public Test::Base {
    public:
        VariableGroupLookup() : Test::Base("Model::Compile::Pipeline::VariableGroupLookup") {}
        bool
        run() override {
            Gecode::Model model;
            const auto cells = model.int_vars(3, 0, 2);
            distinct(model, cells);
            variable_group(model, "corner", {{cells[0]}});
            variable_group(model, "cells", {cells});
            variable_group(model, "cells", {{cells[2]}});
            branch(model, cells, INT_VAR_NONE(), INT_VAL_MIN());
            const CompiledModel compiled = model.compile();
            const ModelVariableGroup group = compiled.variable_group("cells");
            if (!check(group.source == ModelVariableGroupSource::Explicit && group.variables.size() == 3U,
                       "the lookup returns the first group with the name"))
                return false;
            std::unique_ptr<ModelSpace> root = compiled.root();
            DFS<ModelSpace> search(root.get());
            std::unique_ptr<ModelSpace> solution(search.next());
            if (!check(solution && solution->int_values(group) == std::vector<int>({0, 1, 2}),
                       "the found group reads solution values"))
                return false;
            for (const char* name : {"branch-int-0", "absent"})
                try {
                    (void)compiled.variable_group(name);
                    return check(false, "a branch-derived or unknown name is not found");
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
            try {
                (void)CompiledModel().variable_group("cells");
                return check(false, "an empty artifact has no groups");
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            return true;
        }
    } variable_group_lookup;

    class EmptyBranchVariableGroups : public Test::Base {
    public:
        EmptyBranchVariableGroups() : Test::Base("Model::Compile::Pipeline::EmptyBranchVariableGroups") {}
        bool
        run() override {
            Gecode::Model model;
            branch(model, std::vector<IntRef>{}, INT_VAR_NONE(), INT_VAL_MIN());
            branch(model, std::vector<BoolRef>{}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            const auto groups = model.compile(ModelCompileLevel::Direct).variable_groups();
            return groups.size() == 2U && groups[0].name == "branch-int-0" &&
                   groups[0].type == ModelVariableType::Integer &&
                   groups[0].source == ModelVariableGroupSource::Branch && groups[0].variables.empty() &&
                   groups[1].name == "branch-bool-0" && groups[1].type == ModelVariableType::Boolean &&
                   groups[1].source == ModelVariableGroupSource::Branch && groups[1].variables.empty();
        }
    } empty_branch_variable_groups;

}} // namespace Test::Model

// STATISTICS: test-model-compile
