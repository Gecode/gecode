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
#ifndef GECODE_MODEL_RUNTIME_HH
#define GECODE_MODEL_RUNTIME_HH

#include <gecode/model/core.hh>
#include <string_view>
#include <tuple>
#include <utility>

// Compiled execution, branching, output, objectives, and custom posting.
namespace Gecode {

    /**
     * \brief Select retained integer handles for incumbent-based restart
     * relaxation
     *
     * Throws ModelInvalidArgument if the selection is empty or the model
     * already declares one.
     * \ingroup TaskModelModelRuntime
     */
    GECODE_MODEL_EXPORT void restart_relax(Model&, const Model::IntRefArgs&);

    /// Variable families.
    /// \ingroup TaskModelModelCompile
    enum class ModelVariableType : unsigned char { Integer, Boolean, Set, Float };
    /// Origin of a variable group.
    /// \ingroup TaskModelModelCompile
    enum class ModelVariableGroupSource : unsigned char {
        Explicit, ///< Declared with variable_group()
        Branch    ///< The variables of a recorded branching
    };

    /**
     * \brief A named group of compiled variables of one family
     *
     * Returned by CompiledModel::variable_groups() and used by
     * ModelBranchPlan and the group forms of ModelSpace::int_values().
     * \ingroup TaskModelModelCompile
     */
    struct ModelVariableGroup {
        /// The name of the group
        std::string name;
        /// The family of the variables
        ModelVariableType type;
        /// Where the group comes from
        ModelVariableGroupSource source;
        /// The compiled variable indexes
        std::vector<std::uint32_t> variables;
        /// Construct an empty group
        ModelVariableGroup() = default;
        /// Construct a group from its fields
        ModelVariableGroup(std::string name0, ModelVariableType type0, ModelVariableGroupSource source0,
                           std::vector<std::uint32_t> variables0)
            : name(std::move(name0)), type(type0), source(source0), variables(std::move(variables0)) {}

    private:
        friend struct ModelDetail::Access;
        // Only variable_groups() can attach a compiled group's readback authority.
        std::shared_ptr<const ModelDetail::HandleMap> _readback_owner;
        std::size_t _readback_index = 0;
    };

    /**
     * Per-root replacement for recorded integer and Boolean branching.
     *
     * The groups hold compiled variable indexes and are branched on in order.
     * They must cover the variables of the recorded ordinary integer and
     * Boolean branchings and may hold others. root(plan) replaces those
     * branchings, drops their symmetries and never calls their functions. It
     * rejects solution-guided value selection, other unsupported selectors,
     * and artifacts with custom, integer assignment, set or float branchings.
     * \ingroup TaskModelModelBranch
     */
    struct ModelBranchPlan {
        /// The groups to branch on, in order
        std::vector<ModelVariableGroup> groups;
        /// Variable selection for integer groups
        TieBreak<IntVarBranch> int_variable_selection;
        /// Value selection for integer groups
        IntValBranch int_value_selection;
        /// Variable selection for Boolean groups
        BoolVarBranch bool_variable_selection;
        /// Value selection for Boolean groups
        BoolValBranch bool_value_selection;
        /// Construct a plan from its fields
        explicit ModelBranchPlan(std::vector<ModelVariableGroup> groups0 = {},
                                 TieBreak<IntVarBranch> int_variables = {}, IntValBranch int_values = {},
                                 BoolVarBranch bool_variables = {}, BoolValBranch bool_values = {})
            : groups(std::move(groups0)), int_variable_selection(std::move(int_variables)),
              int_value_selection(std::move(int_values)), bool_variable_selection(std::move(bool_variables)),
              bool_value_selection(std::move(bool_values)) {}
    };

    /**
     * Variables that a callback or variable group depends on, by family.
     *
     * Every entry must be a variable identity, an IntRef or IntAux handle
     * for instance; compositions are rejected. A braced list of handles puts
     * each in the field of its family, so {x}, {x, y} and {x, b} work. A
     * braced list of collections fills the fields in order, so {integers},
     * {integers, booleans} and {{}, booleans} work; the position of the float
     * and set fields depends on the enabled variable types.
     * \ingroup TaskModelModelRuntime
     */
    struct ModelDependencies {
    private:
        /// Whether \a Handle is a Ref or Aux handle of some family
        template <class Handle>
        static constexpr bool is_handle =
            std::is_same_v<Handle, Model::IntRef> || std::is_same_v<Handle, Model::IntAux> ||
            std::is_same_v<Handle, Model::BoolRef> || std::is_same_v<Handle, Model::BoolAux>
#ifdef GECODE_HAS_FLOAT_VARS
            || std::is_same_v<Handle, Model::FloatRef> || std::is_same_v<Handle, Model::FloatAux>
#endif
#ifdef GECODE_HAS_SET_VARS
            || std::is_same_v<Handle, Model::SetRef> || std::is_same_v<Handle, Model::SetAux>
#endif
            ;

    public:
        /// Integer dependencies
        Model::IntExprArgs integers;
        /// Boolean dependencies
        Model::BoolExprArgs booleans;
#ifdef GECODE_HAS_FLOAT_VARS
        /// Float dependencies
        Model::FloatExprArgs floats;
#endif
#ifdef GECODE_HAS_SET_VARS
        /// Set dependencies
        Model::SetExprArgs sets;
#endif

        /// No dependencies
        ModelDependencies() = default;
        /// The collection of each family, in field order
        ModelDependencies(Model::IntExprArgs integers0, Model::BoolExprArgs booleans0 = {}
#ifdef GECODE_HAS_FLOAT_VARS
                          ,
                          Model::FloatExprArgs floats0 = {}
#endif
#ifdef GECODE_HAS_SET_VARS
                          ,
                          Model::SetExprArgs sets0 = {}
#endif
                          )
            : integers(std::move(integers0)), booleans(std::move(booleans0))
#ifdef GECODE_HAS_FLOAT_VARS
              ,
              floats(std::move(floats0))
#endif
#ifdef GECODE_HAS_SET_VARS
              ,
              sets(std::move(sets0))
#endif
        {
        }
        /// The variables \a handles, each in the field of its family
        template <class... Handles>
            requires(is_handle<Handles> && ...)
        ModelDependencies(Handles... handles) {
            (add(handles), ...);
        }

    private:
        /// Add the integer variable \a x
        void
        add(const Model::IntExpr& x) {
            integers << x;
        }
        /// Add the Boolean variable \a x
        void
        add(const Model::BoolExpr& x) {
            booleans << x;
        }
#ifdef GECODE_HAS_FLOAT_VARS
        /// Add the float variable \a x
        void
        add(const Model::FloatExpr& x) {
            floats << x;
        }
#endif
#ifdef GECODE_HAS_SET_VARS
        /// Add the set variable \a x
        void
        add(const Model::SetExpr& x) {
            sets << x;
        }
#endif
    };

    /**
     * Record a named group of variables of one family.
     *
     * Exactly one field of \a variables may be nonempty; mixing families
     * throws ModelInvalidArgument. Without variables the group is an empty
     * integer group. An empty \a name throws ModelInvalidArgument.
     * \ingroup TaskModelModelCompile
     */
    GECODE_MODEL_EXPORT void variable_group(Model&, std::string name, const ModelDependencies& variables);

    namespace ModelDetail {
        /// Local indexes of the declared variables of one callback, by family.
        struct DependencySpans {
            /// Integer variables
            std::span<const std::uint32_t> integers;
            /// Boolean variables
            std::span<const std::uint32_t> booleans;
#ifdef GECODE_HAS_FLOAT_VARS
            /// Float variables
            std::span<const std::uint32_t> floats;
#endif
#ifdef GECODE_HAS_SET_VARS
            /// Set variables
            std::span<const std::uint32_t> sets;
#endif
        };
        struct DependencyLookup;
        /// The native variable arrays of a ModelSpace, one per enabled
        /// family in the order of ModelDetail::Families.
        using SpaceVariables = std::tuple<IntVarArray, BoolVarArray
#ifdef GECODE_HAS_FLOAT_VARS
                                          ,
                                          FloatVarArray
#endif
#ifdef GECODE_HAS_SET_VARS
                                          ,
                                          SetVarArray
#endif
                                          >;
    } // namespace ModelDetail

    /**
     * Declared dependencies of one callback, resolved in one space.
     *
     * The indexed accessors select a dependency by its position in the
     * declaration of its family, and int_vars() and its counterparts return
     * the whole declaration of a family. var() selects dependencies by handle
     * or collection and rejects handles that were not declared; resolving
     * all n declared handles of a view takes O(n) time in total.
     * \ingroup TaskModelModelRuntime
     */
    class GECODE_MODEL_EXPORT ModelDependencyView {
        friend struct ModelDetail::Access;
        const ModelSpace* _space;
        ModelDetail::DependencySpans _dependencies;
        /// The context class that diagnostics name
        const char* _owner;
        /// Hash tables for by-handle resolution, built on first use
        mutable std::unique_ptr<ModelDetail::DependencyLookup> _lookup;
        friend class ModelObjectiveReadContext;
        friend class ModelOutputContext;
        friend class ModelPropagatorContext;
        friend class ModelBrancherContext;
        /// View \a dependencies of \a space; \a owner names the context
        ModelDependencyView(const ModelSpace& space, const ModelDetail::DependencySpans& dependencies,
                            const char* owner) noexcept;

    public:
        /// Not copyable
        ModelDependencyView(const ModelDependencyView&) = delete;
        /// Not assignable
        ModelDependencyView& operator=(const ModelDependencyView&) = delete;
        /// Destructor
        ~ModelDependencyView();
        /// Return the declared integer dependencies in declaration order.
        IntVarArgs int_vars() const;
        /// Return the declared Boolean dependencies in declaration order.
        BoolVarArgs bool_vars() const;
#ifdef GECODE_HAS_FLOAT_VARS
        /// Return the declared float dependencies in declaration order.
        FloatVarArgs float_vars() const;
#endif
#ifdef GECODE_HAS_SET_VARS
        /// Return the declared set dependencies in declaration order.
        SetVarArgs set_vars() const;
#endif
        /// Return a declared integer dependency by declaration index.
        IntVar int_var(std::size_t) const;
        /// Return a declared Boolean dependency by declaration index.
        BoolVar bool_var(std::size_t) const;
#ifdef GECODE_HAS_FLOAT_VARS
        /// Return a declared float dependency by declaration index.
        FloatVar float_var(std::size_t) const;
#endif
#ifdef GECODE_HAS_SET_VARS
        /// Return a declared set dependency by declaration index.
        SetVar set_var(std::size_t) const;
#endif
        /// \name Dependencies by handle
        //@{
        /// Return the declared dependency \a x as a native variable
        IntVar var(IntRef x) const;
        IntVar var(Model::IntExpr x) const;
        BoolVar var(BoolRef x) const;
        BoolVar var(Model::BoolExpr x) const;
#ifdef GECODE_HAS_FLOAT_VARS
        FloatVar var(FloatRef x) const;
        FloatVar var(Model::FloatExpr x) const;
#endif
#ifdef GECODE_HAS_SET_VARS
        SetVar var(SetRef x) const;
        SetVar var(Model::SetExpr x) const;
#endif
        /// Return the native list of the open-list handle \a x
        OpenIntVarList var(OpenIntRefList x) const;
        /// Return the native list of the open-list handle \a x
        OpenBoolVarList var(OpenBoolRefList x) const;
        //@}
        /**
         * Return the declared integer dependencies \a x as native variables,
         * in order.
         *
         * \a x may be an argument array, Ref or Aux array, or matrix view.
         * Each entry must be a declared identity, as for var(Model::IntExpr).
         * The other collection forms follow the same rule.
         */
        IntVarArgs var(const Model::IntExprArgs& x) const;
        /// Return the declared Boolean dependencies \a x as native variables.
        BoolVarArgs var(const Model::BoolExprArgs& x) const;
#ifdef GECODE_HAS_FLOAT_VARS
        /// Return the declared float dependencies \a x as native variables.
        FloatVarArgs var(const Model::FloatExprArgs& x) const;
#endif
#ifdef GECODE_HAS_SET_VARS
        /// Return the declared set dependencies \a x as native variables.
        SetVarArgs var(const Model::SetExprArgs& x) const;
#endif
    };

    /// Read-only view of declared dependencies in one candidate or incumbent.
    /// \ingroup TaskModelModelRuntime
    class GECODE_MODEL_EXPORT ModelObjectiveReadContext : public ModelDependencyView {
        friend struct ModelDetail::Access;
        friend class ModelObjectivePruneContext;
        /// View dependencies of a space; \a owner names the context
        ModelObjectiveReadContext(const ModelSpace&, const ModelDetail::DependencySpans&,
                                  const char* owner = "ModelObjectiveReadContext") noexcept;
    };

    /// Mutable candidate view used only while posting an incumbent restriction.
    /// \ingroup TaskModelModelRuntime
    class GECODE_MODEL_EXPORT ModelObjectivePruneContext : public ModelObjectiveReadContext {
        friend struct ModelDetail::Access;
        ModelSpace* _candidate;
        ModelObjectivePruneContext(ModelSpace&, const ModelDetail::DependencySpans&) noexcept;

    public:
        /// Return the candidate space to post the restriction in
        Space& home() const noexcept;
    };

    /// Kind of an output segment.
    /// \ingroup TaskModelModelOutput
    enum class ModelOutputKind : unsigned char {
        Text,        ///< Literal text
        IntScalar,   ///< One integer variable
        BoolScalar,  ///< One Boolean variable
        IntArray,    ///< An integer array
        BoolArray,   ///< A Boolean array
        SetScalar,   ///< One set variable
        SetArray,    ///< A set array
        IntGrid,     ///< An integer matrix
        Callback,    ///< An output callback
        OpenIntList, ///< The created positions of an open integer list
        OpenBoolList ///< The created positions of an open Boolean list
#ifdef GECODE_HAS_FLOAT_VARS
        ,
        FloatScalar, ///< One float variable
        FloatArray   ///< A float array
#endif
    };

    /// Owned formatting metadata for array and grid output.
    /// \ingroup TaskModelModelOutput
    struct ModelOutputFormat {
        /// Text between the elements of a row
        std::string separator = " ";
        /// Text between the rows of a grid
        std::string row_separator = "\n";
        /// Minimum width of each integer, Boolean or float element, 0 for none
        unsigned char width = 0;
        /// Spaces before each row of a grid but the first
        unsigned char row_indent = 0;
        /// Whether Booleans print as true and false rather than 1 and 0
        bool boolalpha = true;
    };

    /**
     * Canonical output declaration exposed by a compiled artifact.
     *
     * A nonempty integer grid with stride zero uses explicit row indexes that
     * the artifact keeps for CompiledModel::render().
     * Copies retain their immutable formatting independently of the artifact.
     * \ingroup TaskModelModelOutput
     */
    struct ModelOutputSegment {
        /// Start position of the segment's data; its meaning depends on kind
        std::uint32_t first;
        /// The distance between the rows of a grid, 0 for explicit row indexes
        std::uint32_t stride;
        /// The number of rows
        std::uint32_t rows;
        /// The number of columns
        std::uint32_t columns;
        /// The kind of segment
        ModelOutputKind kind;
        /// Construct an uninitialized segment
        ModelOutputSegment() = default;
        /// Construct a segment from its fields and formatting
        GECODE_MODEL_EXPORT ModelOutputSegment(std::uint32_t first, std::uint32_t stride, std::uint32_t rows,
                                               std::uint32_t columns, ModelOutputKind kind, const ModelOutputFormat&);
        /// Return formatting owned by this segment, or immutable defaults.
        GECODE_MODEL_EXPORT const ModelOutputFormat& format() const;
        /// Return rows times columns: the variables, or the characters for Text
        std::size_t
        size() const noexcept {
            return static_cast<std::size_t>(rows) * columns;
        }

    private:
        friend struct ModelDetail::Access;
        SharedData<ModelOutputFormat> _format;
    };

    /**
     * \brief Solution view of the declared dependencies of an output
     * callback
     * \ingroup TaskModelModelOutput
     */
    class GECODE_MODEL_EXPORT ModelOutputContext : public ModelDependencyView {
        friend struct ModelDetail::Access;
        std::ostream* _stream;
        ModelOutputContext(const ModelSpace&, std::ostream&, const ModelDetail::DependencySpans&) noexcept;

    public:
        /// Return the stream to write to
        std::ostream& stream() const noexcept;
        /// Return a declared integer dependency by declaration index.
        int int_value(std::size_t) const;
        /// Return a declared Boolean dependency by declaration index.
        bool bool_value(std::size_t) const;
#ifdef GECODE_HAS_FLOAT_VARS
        /// Return the median of a declared float's domain, assigned or not.
        FloatNum float_med(std::size_t) const;
        /// Return a declared float dependency by declaration index.
        FloatVal float_value(std::size_t) const;
#endif
#ifdef GECODE_HAS_SET_VARS
        /// Return a declared set dependency by declaration index.
        IntSet set_value(std::size_t) const;
#endif
        /// \name Values by handle
        //@{
        /// Return the value of the declared dependency \a x
        int value(IntRef x) const;
        bool value(BoolRef x) const;
#ifdef GECODE_HAS_FLOAT_VARS
        FloatVal value(FloatRef x) const;
#endif
#ifdef GECODE_HAS_SET_VARS
        IntSet value(SetRef x) const;
#endif
        //@}
    };

    /// Narrow root-construction context for a custom propagator post.
    /// \ingroup TaskModelModelRuntime
    class GECODE_MODEL_EXPORT ModelPropagatorContext : public ModelDependencyView {
        friend struct ModelDetail::Access;
        ModelSpace* _home;
        ModelPropagatorContext(ModelSpace&, const ModelDetail::DependencySpans&) noexcept;

    public:
        /// Return the space to post in
        Space& home() const noexcept;
    };

    /// Narrow root-construction context for a custom brancher post.
    /// \ingroup TaskModelModelBranch
    class GECODE_MODEL_EXPORT ModelBrancherContext : public ModelDependencyView {
        friend struct ModelDetail::Access;
        ModelSpace* _home;
        const Rnd* _random;
        ModelBrancherContext(ModelSpace&, const ModelDetail::DependencySpans&, const Rnd*) noexcept;

    public:
        /// Return the space to post in
        Space& home() const noexcept;
    };

    /**
     * \brief Custom propagator post callback of post()
     *
     * Runs once per root during root construction, never on clones. See
     * post() for concurrency, exception, and lifetime rules.
     * \ingroup TaskModelModelRuntime
     */
    using ModelPropagatorCallback = std::function<void(ModelPropagatorContext&)>;
    /**
     * \brief Custom brancher post callback of branch()
     *
     * Runs once per root during root construction, never on clones. See
     * post() for concurrency, exception, and lifetime rules.
     * \ingroup TaskModelModelBranch
     */
    using ModelBrancherCallback = std::function<void(ModelBrancherContext&)>;

    namespace ModelDetail {
        struct BranchObjects;
        struct DeclaredMerit;
        struct CompletionGroups;
        struct CompletionVariables;
    } // namespace ModelDetail

    /**
     * Opaque reference to one declared AFC, action or CHB object of type
     * \a Object. ModelSpace::object returns the native object of a root.
     * \ingroup TaskModelModelBranch
     */
    template <class Object>
    class ModelBranchObject {
        friend struct ModelDetail::Access;
        friend struct ModelDetail::DeclaredMerit;
        std::uint32_t _origin, _record;
        ModelBranchObject(std::uint32_t origin, std::uint32_t record) noexcept : _origin(origin), _record(record) {}

    public:
        /// Construct an invalid reference
        ModelBranchObject() noexcept : _origin(0), _record(0) {}
        /// Test whether the reference names a declaration
        bool
        valid() const noexcept {
            return _origin != 0;
        }
    };
    /// \addtogroup TaskModelModelBranch
    /// @{

    /// \name Branching object references
    /// @{

    /// Reference to a declared branching object, see afc(), action(), chb()
    using ModelIntAFC = ModelBranchObject<IntAFC>;
    using ModelBoolAFC = ModelBranchObject<BoolAFC>;
    using ModelIntAction = ModelBranchObject<IntAction>;
    using ModelBoolAction = ModelBranchObject<BoolAction>;
    using ModelIntCHB = ModelBranchObject<IntCHB>;
    using ModelBoolCHB = ModelBranchObject<BoolCHB>;

    /// @}

    /// @}

    /// \addtogroup TaskModelModelBranch
    /// @{

    /**
     * \name Branching object declarations
     *
     * Each declaration is one native object over \a variables, created once
     * per root at its position among the recorded operations and shared by
     * the clones of that root, as a native object copied on clone is. Every
     * entry of \a variables must be an identity, and \a decay must lie in
     * [0,1]. Several branchings can name one declaration through the selector
     * overloads below, and a merit function can read it through
     * ModelSpace::object.
     */
    /// @{

    /// Declare an AFC, action or CHB object over \a variables
    [[nodiscard]] GECODE_MODEL_EXPORT ModelIntAFC afc(Model&, const Model::IntExprArgs& variables, double decay = 1.0);
    [[nodiscard]] GECODE_MODEL_EXPORT ModelBoolAFC afc(Model&, const Model::BoolExprArgs& variables,
                                                       double decay = 1.0);
    [[nodiscard]] GECODE_MODEL_EXPORT ModelIntAction action(Model&, const Model::IntExprArgs& variables,
                                                            double decay = 1.0);
    [[nodiscard]] GECODE_MODEL_EXPORT ModelBoolAction action(Model&, const Model::BoolExprArgs& variables,
                                                             double decay = 1.0);
    [[nodiscard]] GECODE_MODEL_EXPORT ModelIntCHB chb(Model&, const Model::IntExprArgs& variables);
    [[nodiscard]] GECODE_MODEL_EXPORT ModelBoolCHB chb(Model&, const Model::BoolExprArgs& variables);

    /// @}

    /**
     * \name Branching
     *
     * The branchings take the native selectors, tiebreaks of up to four
     * variable selectors, and the optional filter and print functions. A
     * selector may carry merit, tiebreak-limit, value and commit functions as
     * natively. A merit selector without a merit function, a value selector
     * with functions but no value function, a selector with a prebuilt
     * native AFC, action or CHB object, and a compound entry in \a variables
     * throw ModelInvalidArgument. A shared object is named through a
     * declaration handle instead, as in INT_VAR_ACTION_MAX(ModelIntAction).
     * The forms over one identity branch or assign as the native forms over
     * one variable do.
     *
     * The functions run in the native brancher of a root or its clones,
     * possibly on several search threads. Each root copies them, so state
     * captured by value is per root. Otherwise they are shared as described
     * in \ref TaskModelModelRuntime, for every variable family.
     *
     * Last-conflict variable selection and solution-guided value selection
     * are accepted and rejected as natively. Every root and clone of every
     * artifact compiled from the model shares the solution-values handle
     * with the caller, whose positions are those of \a variables as given.
     * Give such a branching variables that can be read back, in the order
     * they are read, so that the handle can be updated from a solution.
     */
    /// @{

    /// Branch on \a variables, each an IntRef or IntAux identity.
    GECODE_MODEL_EXPORT void branch(Model&, const Model::IntExprArgs& variables, const TieBreak<IntVarBranch>&,
                                    const IntValBranch&, IntBranchFilter filter = nullptr,
                                    IntVarValPrint print = nullptr);
    /// Branch on \a variable, an IntRef or IntAux identity.
    GECODE_MODEL_EXPORT void branch(Model&, Model::IntExpr variable, const IntValBranch&,
                                    IntVarValPrint print = nullptr);
    /// Assign \a variables, each an IntRef or IntAux identity.
    GECODE_MODEL_EXPORT void assign(Model&, const Model::IntExprArgs& variables, const TieBreak<IntVarBranch>&,
                                    const IntAssign&, IntBranchFilter filter = nullptr, IntVarValPrint print = nullptr);
    /// Assign \a variable, an IntRef or IntAux identity.
    GECODE_MODEL_EXPORT void assign(Model&, Model::IntExpr variable, const IntAssign&, IntVarValPrint print = nullptr);
    /**
     * \brief Assign the item bins that the conflicts of a multidimensional
     * bin_packing() select
     *
     * Each root posts native assign over those bins at the position of this
     * call, and a ModelBranchPlan does not replace it. The handle must come
     * from this model, or from a model that this model was copied from,
     * directly or through other copies, after the bin_packing() call. Any
     * other handle, including a default one, throws ModelInvalidHandle. Only
     * INT_ASSIGN_MIN, INT_ASSIGN_MED and INT_ASSIGN_MAX are accepted; others
     * throw ModelInvalidArgument.
     */
    GECODE_MODEL_EXPORT void assign(Model&, ModelBinPackingConflicts, const IntAssign&);
    /**
     * \brief Branch on the positions of the open list \a x
     *
     * Each root posts the native open-list branching at the position of
     * this call, and a ModelBranchPlan does not replace it. AFC, action and
     * CHB variable selection throw ModelInvalidArgument.
     */
    GECODE_MODEL_EXPORT void branch(Model&, OpenIntRefList x, const TieBreak<IntVarBranch>&, const IntValBranch&,
                                    IntBranchFilter filter = nullptr, IntVarValPrint print = nullptr);
    /// Branch on the positions of the open list \a x with INT_VAR_NONE()
    /// and INT_VAL_MIN(), as the native default does
    GECODE_MODEL_EXPORT void branch(Model&, OpenIntRefList x);
    /**
     * \brief Branch on the positions of the open Boolean list \a x
     *
     * Posted and rejected as the integer form.
     */
    GECODE_MODEL_EXPORT void branch(Model&, OpenBoolRefList x, const TieBreak<BoolVarBranch>&, const BoolValBranch&,
                                    BoolBranchFilter filter = nullptr, BoolVarValPrint print = nullptr);
    /// Branch on the positions of the open Boolean list \a x with
    /// BOOL_VAR_NONE() and BOOL_VAL_MIN(), as the native default does
    GECODE_MODEL_EXPORT void branch(Model&, OpenBoolRefList x);
    /// Branch on \a variables, each a BoolRef or BoolAux identity.
    GECODE_MODEL_EXPORT void branch(Model&, const Model::BoolExprArgs& variables, const TieBreak<BoolVarBranch>&,
                                    const BoolValBranch&, BoolBranchFilter filter = nullptr,
                                    BoolVarValPrint print = nullptr);
    /// Branch on \a variable, a BoolRef or BoolAux identity.
    GECODE_MODEL_EXPORT void branch(Model&, Model::BoolExpr variable, const BoolValBranch&,
                                    BoolVarValPrint print = nullptr);
    /// Assign \a variables, each a BoolRef or BoolAux identity.
    GECODE_MODEL_EXPORT void assign(Model&, const Model::BoolExprArgs& variables, const TieBreak<BoolVarBranch>&,
                                    const BoolAssign&, BoolBranchFilter filter = nullptr,
                                    BoolVarValPrint print = nullptr);
    /// Assign \a variable, a BoolRef or BoolAux identity.
    GECODE_MODEL_EXPORT void assign(Model&, Model::BoolExpr variable, const BoolAssign&,
                                    BoolVarValPrint print = nullptr);

    /// @}

    /**
     * \brief Record a model-owned custom brancher post with declared
     * \a dependencies
     *
     * \note Follows the timing, concurrency, exception, and lifetime rules
     * of the custom propagator post().
     */
    GECODE_MODEL_EXPORT void branch(Model&, std::string name, const ModelDependencies& dependencies,
                                    ModelBrancherCallback);

    namespace ModelDetail {
        struct SymmetrySpec;
    } // namespace ModelDetail

    /**
     * A symmetry over model handles for LDSB branching, as SymmetryHandle is
     * over variables. A native value symmetry converts implicitly; a native
     * variable symmetry throws ModelInvalidArgument.
     */
    class GECODE_MODEL_EXPORT ModelSymmetryHandle {
        friend struct ModelDetail::SymmetrySpec;
        std::shared_ptr<const ModelDetail::SymmetrySpec> _spec;
        explicit ModelSymmetryHandle(std::shared_ptr<const ModelDetail::SymmetrySpec> spec) noexcept;

    public:
        /// A null handle, which posting rejects
        ModelSymmetryHandle() noexcept = default;
        /// Convert the native value symmetry \a native
        ModelSymmetryHandle(const SymmetryHandle& native);
    };

    class ModelSymmetries;
    /// Traits of %ModelSymmetries
    template <>
    class ArrayTraits<ArgArray<ModelSymmetryHandle>> {
    public:
        /// Type of the storage
        using StorageType = ModelSymmetries;
        /// Type of the elements
        using ValueType = ModelSymmetryHandle;
        /// Type of argument arrays
        using ArgsType = ModelSymmetries;
    };

    /// Collection of model symmetries
    class ModelSymmetries : public ArgArray<ModelSymmetryHandle> {
    public:
        using ArgArray<ModelSymmetryHandle>::ArgArray;
        /// Construct an empty collection
        ModelSymmetries() = default;
    };

    /**
     * \name Branching symmetries
     *
     * Model forms of the native LDSB symmetry builders. Every variable must
     * be an identity. The value builders over IntArgs, IntSet and bounds are
     * the native ones. Like the native forms over a variable, the forms over
     * a variable read its declared bounds when the branching is posted and
     * cover every value between them, including gaps in its domain. A
     * symmetry over variables the branching does not branch on throws
     * Int::LDSBUnbranchedVariable at posting.
     */
    /// @{

    /// Variables in \a x are interchangeable
    GECODE_MODEL_EXPORT ModelSymmetryHandle variable_symmetry(const Model::IntExprArgs& x);
    /// Variables in \a x are interchangeable
    GECODE_MODEL_EXPORT ModelSymmetryHandle variable_symmetry(const Model::BoolExprArgs& x);
    /// The variables of \a x at \a indices are interchangeable
    GECODE_MODEL_EXPORT ModelSymmetryHandle variable_symmetry(const Model::IntExprArgs& x, const IntArgs& indices);
    /// Variable sequences of size \a ss in \a x are interchangeable
    GECODE_MODEL_EXPORT ModelSymmetryHandle variable_sequence_symmetry(const Model::IntExprArgs& x, int ss);
    /// Variable sequences of size \a ss in \a x are interchangeable
    GECODE_MODEL_EXPORT ModelSymmetryHandle variable_sequence_symmetry(const Model::BoolExprArgs& x, int ss);
    /// The values between the declared bounds of \a x are interchangeable
    GECODE_MODEL_EXPORT ModelSymmetryHandle value_symmetry(Model::IntExpr x);
    /// The values between the declared bounds of \a x can be reflected
    GECODE_MODEL_EXPORT ModelSymmetryHandle values_reflect(Model::IntExpr x);
    /// The rows of \a m are interchangeable
    GECODE_MODEL_EXPORT ModelSymmetryHandle rows_interchange(const Model::IntRefMatrix& m);
    /// The rows of \a m are interchangeable
    GECODE_MODEL_EXPORT ModelSymmetryHandle rows_interchange(const Model::BoolRefMatrix& m);
    /// The columns of \a m are interchangeable
    GECODE_MODEL_EXPORT ModelSymmetryHandle columns_interchange(const Model::IntRefMatrix& m);
    /// The columns of \a m are interchangeable
    GECODE_MODEL_EXPORT ModelSymmetryHandle columns_interchange(const Model::BoolRefMatrix& m);
    /// The rows of \a m can be reflected
    GECODE_MODEL_EXPORT ModelSymmetryHandle rows_reflect(const Model::IntRefMatrix& m);
    /// The rows of \a m can be reflected
    GECODE_MODEL_EXPORT ModelSymmetryHandle rows_reflect(const Model::BoolRefMatrix& m);
    /// The columns of \a m can be reflected
    GECODE_MODEL_EXPORT ModelSymmetryHandle columns_reflect(const Model::IntRefMatrix& m);
    /// The columns of \a m can be reflected
    GECODE_MODEL_EXPORT ModelSymmetryHandle columns_reflect(const Model::BoolRefMatrix& m);
    /// The square matrix \a m can be reflected around its main diagonal
    GECODE_MODEL_EXPORT ModelSymmetryHandle diagonal_reflect(const Model::IntRefMatrix& m);
    /// The square matrix \a m can be reflected around its main diagonal
    GECODE_MODEL_EXPORT ModelSymmetryHandle diagonal_reflect(const Model::BoolRefMatrix& m);
#ifdef GECODE_HAS_SET_VARS
    /// Variables in \a x are interchangeable
    GECODE_MODEL_EXPORT ModelSymmetryHandle variable_symmetry(const Model::SetExprArgs& x);
    /// Variable sequences of size \a ss in \a x are interchangeable
    GECODE_MODEL_EXPORT ModelSymmetryHandle variable_sequence_symmetry(const Model::SetExprArgs& x, int ss);
    /// The rows of \a m are interchangeable
    GECODE_MODEL_EXPORT ModelSymmetryHandle rows_interchange(const Model::SetRefMatrix& m);
    /// The columns of \a m are interchangeable
    GECODE_MODEL_EXPORT ModelSymmetryHandle columns_interchange(const Model::SetRefMatrix& m);
    /// The rows of \a m can be reflected
    GECODE_MODEL_EXPORT ModelSymmetryHandle rows_reflect(const Model::SetRefMatrix& m);
    /// The columns of \a m can be reflected
    GECODE_MODEL_EXPORT ModelSymmetryHandle columns_reflect(const Model::SetRefMatrix& m);
    /// The square matrix \a m can be reflected around its main diagonal
    GECODE_MODEL_EXPORT ModelSymmetryHandle diagonal_reflect(const Model::SetRefMatrix& m);
#endif

    /// @}

    /**
     * \name Branching with symmetry breaking
     *
     * Branch as the plain overloads do, with LDSB over \a symmetries, as
     * native posting does. Value selections that native LDSB rejects throw
     * Int::LDSBBadValueSelection.
     */
    /// @{

    /// Branch on \a variables with symmetry breaking by \a symmetries
    GECODE_MODEL_EXPORT void branch(Model&, const Model::IntExprArgs& variables, const TieBreak<IntVarBranch>&,
                                    const IntValBranch&, const ModelSymmetries& symmetries,
                                    IntBranchFilter filter = nullptr, IntVarValPrint print = nullptr);
    GECODE_MODEL_EXPORT void branch(Model&, const Model::BoolExprArgs& variables, const TieBreak<BoolVarBranch>&,
                                    const BoolValBranch&, const ModelSymmetries& symmetries,
                                    BoolBranchFilter filter = nullptr, BoolVarValPrint print = nullptr);
#ifdef GECODE_HAS_SET_VARS
    GECODE_MODEL_EXPORT void branch(Model&, const Model::SetExprArgs& variables, const TieBreak<SetVarBranch>&,
                                    const SetValBranch&, const ModelSymmetries& symmetries,
                                    SetBranchFilter filter = nullptr, SetVarValPrint print = nullptr);
#endif

    /// @}

    /// @}

    /// \addtogroup TaskModelModelRuntime
    /// @{

    /**
     * \name Objectives
     *
     * A model has at most one objective; declaring a second one throws
     * ModelInvalidArgument.
     */
    /// @{

    /// Minimize or maximize the integer expression \a x
    GECODE_MODEL_EXPORT void minimize(Model&, Model::IntExpr x);
    GECODE_MODEL_EXPORT void maximize(Model&, Model::IntExpr x);
    /// Optimize a nonempty ordered list of integer expressions lexicographically.
    GECODE_MODEL_EXPORT void minimize(Model&, const Model::IntExprArgs&);
    /// Optimize a nonempty ordered list of integer expressions lexicographically.
    GECODE_MODEL_EXPORT void maximize(Model&, const Model::IntExprArgs&);

    /// @}

    /**
     * \name Trace declarations
     *
     * Each declaration posts the native trace recorder once per root, at its
     * position among the recorded operations, so a trace of \a te events
     * reaches \a t as it does after native trace(). It reports what the root
     * posts, which optimization may merge or remove. Every entry of \a x must
     * be an identity; the traced variables stay live and are not merged
     * with others. As natively, a declaration without variables or without
     * matching events records nothing. As natively, a root that posts a second
     * general trace throws MoreThanOneTracer. The model borrows \a t, which
     * must outlive every root lowered from it and every clone or search space
     * derived from those roots.
     */
    /// @{

    /// Trace the integer variables \a x
    GECODE_MODEL_EXPORT void trace(Model&, const Model::IntExprArgs& x,
                                   int te = (TE_INIT | TE_PRUNE | TE_FIX | TE_FAIL | TE_DONE),
                                   IntTracer& t = StdIntTracer::def);
    /// Trace the Boolean variables \a x
    GECODE_MODEL_EXPORT void trace(Model&, const Model::BoolExprArgs& x,
                                   int te = (TE_INIT | TE_PRUNE | TE_FIX | TE_FAIL | TE_DONE),
                                   BoolTracer& t = StdBoolTracer::def);
#ifdef GECODE_HAS_FLOAT_VARS
    /// Trace the float variables \a x
    GECODE_MODEL_EXPORT void trace(Model&, const Model::FloatExprArgs& x,
                                   int te = (TE_INIT | TE_PRUNE | TE_FIX | TE_FAIL | TE_DONE),
                                   FloatTracer& t = StdFloatTracer::def);
#endif
#ifdef GECODE_HAS_SET_VARS
    /// Trace the set variables \a x
    GECODE_MODEL_EXPORT void trace(Model&, const Model::SetExprArgs& x,
                                   int te = (TE_INIT | TE_PRUNE | TE_FIX | TE_FAIL | TE_DONE),
                                   SetTracer& t = StdSetTracer::def);
#endif
    /**
     * Trace propagation, commits and posting. A root that posts a second
     * general trace throws MoreThanOneTracer.
     */
    GECODE_MODEL_EXPORT void trace(Model&, int te = (TE_PROPAGATE | TE_COMMIT | TE_POST), Tracer& t = StdTracer::def);

    /// @}

    /// @}

    /// \addtogroup TaskModelModelOutput
    /// @{

    /**
     * \name Output declarations
     *
     * Output is rendered in declaration order by CompiledModel::render()
     * and ModelScript::print().
     */
    /// @{

    /// Output the literal \a text
    GECODE_MODEL_EXPORT void output_text(Model&, std::string text);
    /// Output the value of \a x with \a format
    GECODE_MODEL_EXPORT void output(Model&, IntRef x, const ModelOutputFormat& format = {});
    GECODE_MODEL_EXPORT void output(Model&, BoolRef x, const ModelOutputFormat& format = {});
    /// Output the created positions of the open list \a x with \a format
    GECODE_MODEL_EXPORT void output(Model&, OpenIntRefList x, const ModelOutputFormat& format = {});
    GECODE_MODEL_EXPORT void output(Model&, OpenBoolRefList x, const ModelOutputFormat& format = {});

#ifdef GECODE_HAS_FLOAT_VARS
    GECODE_MODEL_EXPORT void output(Model&, FloatRef x, const ModelOutputFormat& format = {});
#endif

    /// @}

    /// @}

#ifdef GECODE_HAS_FLOAT_VARS
    /// \addtogroup TaskModelModelBranch
    /// @{

    /// Branch on \a variables, each a FloatRef or FloatAux identity, as the
    /// integer branching does.
    GECODE_MODEL_EXPORT void branch(Model&, const Model::FloatExprArgs& variables, const TieBreak<FloatVarBranch>&,
                                    const FloatValBranch&, FloatBranchFilter filter = nullptr,
                                    FloatVarValPrint print = nullptr);
    /// Branch on \a variable, a FloatRef or FloatAux identity.
    GECODE_MODEL_EXPORT void branch(Model&, Model::FloatExpr variable, const FloatValBranch&,
                                    FloatVarValPrint print = nullptr);
    /// Assign \a variables, each a FloatRef or FloatAux identity.
    GECODE_MODEL_EXPORT void assign(Model&, const Model::FloatExprArgs& variables, const TieBreak<FloatVarBranch>&,
                                    const FloatAssign&, FloatBranchFilter filter = nullptr,
                                    FloatVarValPrint print = nullptr);
    /// Assign \a variable, a FloatRef or FloatAux identity.
    GECODE_MODEL_EXPORT void assign(Model&, Model::FloatExpr variable, const FloatAssign&,
                                    FloatVarValPrint print = nullptr);
    /// @}
    /// Output the values of \a x with \a format
    /// \ingroup TaskModelModelOutput
    GECODE_MODEL_EXPORT void output(Model&, Model::FloatRefArray x, const ModelOutputFormat& format = {});
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    /**
     * \brief Minimize the float variable \a x
     *
     * Each solution must improve on the previous one by more than \a step,
     * as for FloatMinimizeSpace. Throws ModelInvalidArgument if \a step is
     * negative or not finite.
     * \ingroup TaskModelModelRuntime
     */
    GECODE_MODEL_EXPORT void minimize(Model&, Model::FloatExpr x, FloatNum step = 0.0);
    /**
     * \brief Maximize the float variable \a x
     *
     * Each solution must improve on the previous one by more than \a step,
     * as for FloatMaximizeSpace. Throws ModelInvalidArgument if \a step is
     * negative or not finite.
     * \ingroup TaskModelModelRuntime
     */
    GECODE_MODEL_EXPORT void maximize(Model&, Model::FloatExpr x, FloatNum step = 0.0);
#endif

#ifdef GECODE_HAS_SET_VARS
    /// \addtogroup TaskModelModelBranch
    /// @{

    /// Branch on \a variables, each a SetRef or SetAux identity, as the
    /// integer branching does.
    GECODE_MODEL_EXPORT void branch(Model&, const Model::SetExprArgs& variables, const TieBreak<SetVarBranch>&,
                                    const SetValBranch&, SetBranchFilter filter = nullptr,
                                    SetVarValPrint print = nullptr);
    /// Branch on \a variable, a SetRef or SetAux identity.
    GECODE_MODEL_EXPORT void branch(Model&, Model::SetExpr variable, const SetValBranch&,
                                    SetVarValPrint print = nullptr);
    /// Assign \a variables, each a SetRef or SetAux identity.
    GECODE_MODEL_EXPORT void assign(Model&, const Model::SetExprArgs& variables, const TieBreak<SetVarBranch>&,
                                    const SetAssign&, SetBranchFilter filter = nullptr, SetVarValPrint print = nullptr);
    /// Assign \a variable, a SetRef or SetAux identity.
    GECODE_MODEL_EXPORT void assign(Model&, Model::SetExpr variable, const SetAssign&, SetVarValPrint print = nullptr);
    /// @}
#endif
    /// \addtogroup TaskModelModelOutput
    /// @{

    /// \name Output declarations
    /// @{

#ifdef GECODE_HAS_SET_VARS
    /// Output the value or values of \a x with \a format
    GECODE_MODEL_EXPORT void output(Model&, SetRef x, const ModelOutputFormat& format = {});
    /// Output the values of \a x with \a format
    GECODE_MODEL_EXPORT void output(Model&, Model::SetRefArray x, const ModelOutputFormat& format = {});
#endif
    /// Output the values of \a x with \a format
    GECODE_MODEL_EXPORT void output(Model&, Model::IntRefArray x, const ModelOutputFormat& format = {});
    /// Output the values of \a x with \a format
    GECODE_MODEL_EXPORT void output(Model&, Model::BoolRefArray x, const ModelOutputFormat& format = {});
    /// Output the values of \a x as a grid, with \a format
    GECODE_MODEL_EXPORT void output(Model&, Model::IntRefMatrix x, const ModelOutputFormat& format = {});
    /**
     * \brief Output the values of \a x as a grid, with \a format
     *
     * Recorded as one array segment per row with the row separator as text
     * between them; the other families follow the same rule.
     */
    GECODE_MODEL_EXPORT void output(Model&, Model::BoolRefMatrix x, const ModelOutputFormat& format = {});
#ifdef GECODE_HAS_SET_VARS
    /// Output the values of \a x as a grid, as above
    GECODE_MODEL_EXPORT void output(Model&, Model::SetRefMatrix x, const ModelOutputFormat& format = {});
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    /// Output the values of \a x as a grid, as above
    GECODE_MODEL_EXPORT void output(Model&, Model::FloatRefMatrix x, const ModelOutputFormat& format = {});
#endif

    /// @}
    /**
     * \brief Record an output callback that renders the declared
     * \a dependencies
     *
     * Auxiliary dependencies must be retained with Model::keep.
     *
     * \note Runs during render(), on the caller's thread. Callbacks are
     * shared as described in \ref TaskModelModelRuntime.
     */
    GECODE_MODEL_EXPORT void output_callback(Model&, std::string name, const ModelDependencies& dependencies,
                                             ModelOutputCallback);
    /// @}

    /// \addtogroup TaskModelModelRuntime
    /// @{

    /**
     * \brief Record a model-owned custom propagator post with declared
     * \a dependencies
     *
     * \note Runs once per root while the root is built, never on clones.
     * Callbacks are shared as described in \ref TaskModelModelRuntime; the
     * posted propagator follows native rules.
     */
    GECODE_MODEL_EXPORT void post(Model&, std::string name, const ModelDependencies& dependencies,
                                  ModelPropagatorCallback);
    /**
     * \brief Record one objective with a candidate cut and non-mutating
     * comparison
     *
     * \note The pruning callback runs in ModelSpace::constrain() and the
     * comparison callback in ModelSpace::compare(), possibly on several
     * search threads. A pruning exception on a parallel BAB worker thread
     * terminates the process. Callbacks are shared as described in
     * \ref TaskModelModelRuntime.
     */
    GECODE_MODEL_EXPORT void custom_objective(Model&, const ModelDependencies& dependencies,
                                              ModelObjectivePruneCallback, ModelObjectiveCompareCallback);
    /// @}

    /**
     * \brief A reusable immutable compiled artifact
     *
     * \note Const members read shared immutable state and may be called
     * concurrently from several threads, provided any user callbacks they
     * invoke (and any output stream passed to render()) are synchronized.
     * \ingroup TaskModelModelCompile
     */
    class GECODE_MODEL_EXPORT CompiledModel {
        friend struct ModelDetail::Access;
        std::shared_ptr<const ModelDetail::CompiledStore> _store;
        std::shared_ptr<const ModelDetail::RuntimeDescriptor> _runtime;
        std::uint64_t _pass_mask;
        ModelCompileLevel _level;
        ModelCompileReport _report;
        CompiledModel(std::shared_ptr<const ModelDetail::CompiledStore> store,
                      std::shared_ptr<const ModelDetail::RuntimeDescriptor> runtime, ModelCompileLevel level,
                      std::uint64_t pass_mask, ModelCompileReport report)
            : _store(std::move(store)), _runtime(std::move(runtime)), _pass_mask(pass_mask), _level(level),
              _report(report) {}

    public:
        /// Construct an empty artifact, which root() rejects
        CompiledModel() : _pass_mask(0), _level(ModelCompileLevel::Direct) {}
        /// Return the compilation level
        ModelCompileLevel
        level() const noexcept {
            return _level;
        }
        /// Compile stages used, in execution order; excludes native root posting.
        std::vector<std::string> pass_names() const;
        /// Return the compilation report
        const ModelCompileReport&
        report() const noexcept {
            return _report;
        }
        /// \name Artifact size
        //@{
        /// Return the number of compiled variables or operations
        std::size_t int_var_count() const noexcept;
        std::size_t bool_var_count() const noexcept;
#ifdef GECODE_HAS_FLOAT_VARS
        std::size_t float_var_count() const noexcept;
#endif
#ifdef GECODE_HAS_SET_VARS
        std::size_t set_var_count() const noexcept;
#endif
        std::size_t operation_count() const noexcept;
        //@}
        /// Test whether the model declares an objective
        bool has_objective() const noexcept;
        /// Return the objective sense; throws ModelInvalidState without one
        Sense objective_sense() const;
        /// Return the declared and branching variable groups
        std::vector<ModelVariableGroup> variable_groups() const;
        /**
         * \brief Return the first group declared with variable_group() under
         * \a name
         *
         * Throws ModelInvalidArgument if no declared group has that name.
         */
        ModelVariableGroup variable_group(const std::string& name) const;
        /**
         * \name Borrowed artifact data
         *
         * The spans and text borrow the artifact's immutable data. They stay
         * valid while this CompiledModel or a copy of it exists.
         */
        //@{
        /// Return the integer domains, by compiled index
        std::span<const ModelIntDomain> int_domains() const noexcept;
        /// Return the Boolean domains, by compiled index
        std::span<const ModelBoolDomain> bool_domains() const noexcept;
        /// Return the output segments in declaration order
        std::span<const ModelOutputSegment> output_segments() const noexcept;
        /**
         * \brief Return the text of segment \a segment_index, which is not
         * null-terminated
         *
         * Throws ModelOutOfRange if \a segment_index is out of range and
         * ModelInvalidArgument if the segment is not text.
         */
        std::string_view output_text(std::size_t segment_index) const;
        /**
         * Return the authored indexes of the variables that callback segment
         * \a segment_index declares, family by family in declaration order.
         *
         * The authored index of a variable is its position among the variables
         * of its family, Aux variables included, in the order the authoring
         * model created them. These are not the compiled indexes that
         * ModelOutputSegment::first addresses; the two differ when compilation
         * drops or aliases variables.
         *
         * Throws ModelOutOfRange if \a segment_index is out of range and
         * ModelInvalidArgument if the segment is not a callback.
         */
        std::span<const std::uint32_t> output_callback_dependencies(std::size_t segment_index) const;
        //@}
        /**
         * \brief Render declared output from this space's current, possibly
         * partial state
         *
         * Throws ModelInvalidState for an empty artifact and
         * ModelInvalidHandle for a space of another artifact.
         */
        void render(std::ostream&, const ModelSpace&) const;
        /**
         * \brief Create a root space with the recorded branchings
         *
         * Throws ModelInvalidState for an empty artifact.
         *
         * \note Safe to call concurrently on a shared CompiledModel; each call
         * returns an independent root space. Recorded post() callbacks run
         * concurrently when roots are created concurrently.
         */
        [[nodiscard]] std::unique_ptr<ModelSpace> root() const;
        /**
         * \brief Create a root using the replacement contract in
         * ModelBranchPlan
         *
         * Throws ModelInvalidState for an empty artifact.
         *
         * \note Safe to call concurrently on a shared CompiledModel; each call
         * returns an independent root space. Recorded post() callbacks run
         * concurrently when roots are created concurrently.
         */
        [[nodiscard]] std::unique_ptr<ModelSpace> root(const ModelBranchPlan&) const;
    };

    /// When a ModelSpace subclass lowers the compiled operations.
    /// \ingroup TaskModelModelRuntime
    enum class ModelLowering : unsigned char {
        Now,     ///< During construction
        Deferred ///< When the subclass calls ModelSpace::lower
    };

    /**
     * \brief Ordinary Gecode Space that posts a compiled model
     *
     * The protected members serve ModelScript and other subclasses that
     * construct spaces from a compiled model.
     * \ingroup TaskModelModelRuntime
     */
    class GECODE_MODEL_EXPORT ModelSpace : public Space {
        friend struct ModelDetail::Access;
        /// The runtime state shared with the artifact and every related space
        std::shared_ptr<const ModelDetail::RuntimeDescriptor> _runtime;
        /// The lowered variables of every enabled family, by compiled index
        ModelDetail::SpaceVariables _variables;
        /// The objective variables in space memory, or null when the
        /// objective has none
        ModelDetail::ObjectiveState* _objective;
        /// The declared branching objects of the root, shared by its clones
        std::shared_ptr<const ModelDetail::BranchObjects> _branch_objects;
        /// The native integer open lists by declaration, or null without
        /// open lists; entries of Boolean lists are empty handles
        OpenIntVarList* _open_int_lists;
        /// The native Boolean open lists by declaration, as the integer ones
        OpenBoolVarList* _open_bool_lists;
        /// The selections of the completion groups of the root, shared by its
        /// clones; null without groups and in a completion trial
        std::shared_ptr<const ModelDetail::CompletionGroups> _completion;
        /// The variables of each completion group, in space memory
        ModelDetail::CompletionVariables* _completion_variables;
        /// Whether the variable arrays hold only the retained variables
        bool _retained_only;
        ModelSpace(const ModelDetail::CompiledStore&, std::shared_ptr<const ModelDetail::RuntimeDescriptor>);
        ModelSpace(const ModelDetail::CompiledStore&, std::shared_ptr<const ModelDetail::RuntimeDescriptor>,
                   const ModelDetail::ConfiguredBranchPlan&);
        ModelSpace(const ModelDetail::CompiledStore&, std::shared_ptr<const ModelDetail::RuntimeDescriptor>,
                   ModelLowering);
        /// Post the compiled operations of \a store, see lower().
        void lower_store(const ModelDetail::CompiledStore& store, const ModelDetail::ConfiguredBranchPlan* plan);
        /** Whether this space declares an objective of any family. */
        bool declares_objective() const;
        /** Whether both spaces share objective declaration, family, sense and dimension. */
        bool same_objective(const ModelSpace&) const;

    protected:
        /**
         * Create the variables of \a compiled, sharing its runtime state, and
         * lower its operations as \a lowering says.
         *
         * A subclass that defers lowering calls lower() and finish_retention()
         * itself once its own setup is complete. Until then the space holds
         * every compiled variable and handles resolve among all of them.
         * \a compiled needs to outlive only the construction, including a
         * deferred lower(). Throws ModelInvalidState if \a compiled is empty.
         */
        ModelSpace(const CompiledModel& compiled, ModelLowering lowering);
        /**
         * Post the compiled operations of \a compiled into this space,
         * replacing recorded integer and Boolean branchings with \a plan when
         * given. When lowering posts propagators for root propagation only,
         * it propagates the space once and then removes them.
         *
         * Requires that \a compiled built this space and that
         * finish_retention() has not run yet. Throws ModelInvalidArgument for
         * another compiled model and validates \a plan as
         * CompiledModel::root(plan) does.
         */
        void lower(const CompiledModel& compiled, const ModelBranchPlan* plan = nullptr);
        /// Keep only the retained variables; later calls do nothing.
        void finish_retention();
        /**
         * Keep only the retained variables that declared output, a custom
         * objective or restart relaxation reads; later calls to either
         * finish function do nothing.
         *
         * For frontends that read solutions back only through render().
         * Afterwards var() and value readback of other handles throw
         * ModelInvalidHandle, and CompiledModel::render rejects the space.
         */
        void finish_output_retention();
#ifdef GECODE_HAS_FLOAT_VARS
        /**
         * \brief Replace the float BAB step declared by the objective
         *
         * For the Script driver's -step option. Does nothing unless the
         * objective is a float objective, and then throws
         * ModelInvalidArgument if \a step is negative or not finite.
         */
        void float_step(FloatNum step);
        /**
         * \brief Set the float BAB step relative to the incumbent objective
         *
         * For the Script driver's -rel-step option. A solution must then
         * improve on the incumbent objective v by more than
         * max(step, rel_step*|v|). Does nothing unless the objective is a
         * float objective, and then throws ModelInvalidArgument unless
         * 0 <= \a rel_step < 1.
         */
        void float_rel_step(FloatNum rel_step);
#endif
        /// Return whether \a compiled is empty.
        static bool compiled_empty(const CompiledModel& compiled) noexcept;
        /// Return the variables that restart relaxation selects, each once, in
        /// declaration order; empty when it selects none. Requires
        /// finish_retention().
        IntVarArgs restart_relaxation() const;
        /// Render the declared output from this space's current, possibly
        /// partial state.
        void render(std::ostream&) const;
#ifdef GECODE_HAS_FLOAT_VARS
        /// Throw ModelInvalidArgument if a float objective of \a compiled cannot use \a step
        static void check_float_step(const CompiledModel& compiled, FloatNum step);
        /// Throw ModelInvalidArgument if a float objective of \a compiled cannot use \a rel_step
        static void check_float_rel_step(const CompiledModel& compiled, FloatNum rel_step);
#endif
    public:
        /// Constructor for cloning \a s
        ModelSpace(ModelSpace& s);
        /// Return a clone
        Space* copy() override;
        /**
         * \brief Constrain by the objective of the solution \a best
         *
         * Posts the cut of a declared objective; does nothing without one.
         * Throws ModelInvalidArgument if \a best has another objective.
         */
        void constrain(const Space& best) override;
        /**
         * \brief Compare the objectives of this space and \a other
         *
         * Throws ModelInvalidArgument unless both spaces declare the same
         * objective.
         */
        SpaceComparison compare(const Space& other) const override;
        /**
         * \brief Accept a solved space whose completion variables can be completed
         *
         * Accepts at once when every variable of flatzinc_completion_branch
         * is assigned. Otherwise searches a clone with their branchings under
         * \a options.stop and adds that work to \a stat.
         */
        SolutionCheck check_solution(Search::Statistics& stat, const Search::Options& options) override;
        /// Run the native hook, except in portfolio search
        void hub(HubContext& hc) override;
        /// \name Variables by handle
        //@{
        /**
         * \brief Return the variable of the retained handle \a x
         *
         * Throws ModelInvalidHandle if \a x is invalid, of another model,
         * or not retained.
         */
        IntVar var(IntRef x) const;
        BoolVar var(BoolRef x) const;
#ifdef GECODE_HAS_FLOAT_VARS
        FloatVar var(FloatRef x) const;
#endif
#ifdef GECODE_HAS_SET_VARS
        SetVar var(SetRef x) const;
#endif
        /**
         * \brief Return the native list of the open-list handle \a x
         *
         * Throws ModelInvalidHandle if \a x is invalid or of an unrelated
         * model.
         */
        OpenIntVarList var(OpenIntRefList x) const;
        /// Return the native list of the open-list handle \a x, as above
        OpenBoolVarList var(OpenBoolRefList x) const;
        //@}
        /**
         * Return the variables of the integer handles \a x, in order and
         * with repeats.
         *
         * \a x may be an argument array, Ref array, or matrix selection. Each
         * entry must be a retained Ref of this model, else ModelInvalidHandle
         * names its position. The other families follow the same rule.
         */
        IntVarArgs var(const Model::IntRefArgs& x) const;
        /// Return the variables of the Boolean handles \a x, in order.
        BoolVarArgs var(const Model::BoolRefArgs& x) const;
        /**
         * \brief Return the assigned values of the integer handles \a x, in order
         *
         * \a x may be an array, a matrix row, column or slice, or a braced
         * list of handles; the other families follow the same rule. Throws
         * ModelInvalidHandle as var(), and ModelInvalidState if a variable
         * is not assigned.
         */
        std::vector<int> values(const Model::IntRefArgs& x) const;
        /**
         * \brief Return the assigned values of the Boolean handles \a x, in order
         *
         * Each value is 0 or 1; unsigned char avoids std::vector<bool>.
         */
        std::vector<unsigned char> values(const Model::BoolRefArgs& x) const;
        /**
         * \brief Copy assigned values selected by a compiled integer group
         *
         * The group readers are named by family, since the family of a
         * group is known only at run time. They throw as values().
         */
        std::vector<int> int_values(const ModelVariableGroup&) const;
        /** Copy assigned values selected by a compiled Boolean group. */
        std::vector<unsigned char> bool_values(const ModelVariableGroup&) const;
#ifdef GECODE_HAS_FLOAT_VARS
        /// Return the variables of the float handles \a x, in order.
        FloatVarArgs var(const Model::FloatRefArgs& x) const;
        /// Return the assigned intervals of the float handles \a x, in order
        std::vector<FloatVal> values(const Model::FloatRefArgs& x) const;
        /** Copy assigned intervals selected by a compiled float group. */
        std::vector<FloatVal> float_values(const ModelVariableGroup&) const;
        /**
         * \brief Return the value of the float objective
         *
         * Throws ModelInvalidState without a float objective or if it is
         * not assigned.
         */
        FloatVal float_objective_value() const;
#endif
#ifdef GECODE_HAS_SET_VARS
        /// Return the variables of the set handles \a x, in order.
        SetVarArgs var(const Model::SetRefArgs& x) const;
        /// Return the assigned sets of the set handles \a x, in order
        std::vector<IntSet> values(const Model::SetRefArgs& x) const;
        /** Copy assigned sets selected by a compiled set group. */
        std::vector<IntSet> set_values(const ModelVariableGroup&) const;
#endif
        /**
         * \brief Read a scalar integer objective
         *
         * Lexicographic objectives have no scalar value; read them with
         * lex_objective_values(). Throws ModelInvalidState without a scalar
         * integer objective or if it is not assigned.
         */
        int objective_value() const;
        /**
         * \brief Read a lexicographic objective, in declaration order
         *
         * Throws ModelInvalidState without a lexicographic objective or if a
         * component is not assigned.
         */
        std::vector<int> lex_objective_values() const;
        /**
         * \name Declared branching objects
         *
         * Return the native object of a declaration in this root; a handle
         * of another model or a default handle throws ModelInvalidHandle.
         */
        //@{
        /// Return the native object of declaration \a h
        const IntAFC& object(ModelIntAFC h) const;
        const BoolAFC& object(ModelBoolAFC) const;
        const IntAction& object(ModelIntAction) const;
        const BoolAction& object(ModelBoolAction) const;
        const IntCHB& object(ModelIntCHB) const;
        const BoolCHB& object(ModelBoolCHB) const;
        //@}
    };

    /// \addtogroup TaskModelModelBranch
    /// @{

    /**
     * \name Selectors over declared branching objects
     *
     * Select as the native selector over a shared object does, reading the
     * declared object of the root. The variables of the branching must be
     * the declared variables, in order. Posting rejects a handle of another
     * model or a default handle with ModelInvalidHandle.
     */
    /// @{

    /// Select as the native selector of the same name, over declaration \a h
    GECODE_MODEL_EXPORT IntVarBranch INT_VAR_AFC_MIN(ModelIntAFC h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT IntVarBranch INT_VAR_AFC_MAX(ModelIntAFC h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT IntVarBranch INT_VAR_AFC_SIZE_MIN(ModelIntAFC h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT IntVarBranch INT_VAR_AFC_SIZE_MAX(ModelIntAFC h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT IntVarBranch INT_VAR_ACTION_MIN(ModelIntAction h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT IntVarBranch INT_VAR_ACTION_MAX(ModelIntAction h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT IntVarBranch INT_VAR_ACTION_SIZE_MIN(ModelIntAction h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT IntVarBranch INT_VAR_ACTION_SIZE_MAX(ModelIntAction h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT IntVarBranch INT_VAR_CHB_MIN(ModelIntCHB h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT IntVarBranch INT_VAR_CHB_MAX(ModelIntCHB h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT IntVarBranch INT_VAR_CHB_SIZE_MIN(ModelIntCHB h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT IntVarBranch INT_VAR_CHB_SIZE_MAX(ModelIntCHB h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT BoolVarBranch BOOL_VAR_AFC_MIN(ModelBoolAFC h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT BoolVarBranch BOOL_VAR_AFC_MAX(ModelBoolAFC h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT BoolVarBranch BOOL_VAR_ACTION_MIN(ModelBoolAction h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT BoolVarBranch BOOL_VAR_ACTION_MAX(ModelBoolAction h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT BoolVarBranch BOOL_VAR_CHB_MIN(ModelBoolCHB h, BranchTbl tbl = nullptr);
    GECODE_MODEL_EXPORT BoolVarBranch BOOL_VAR_CHB_MAX(ModelBoolCHB h, BranchTbl tbl = nullptr);

    /// @}

    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
