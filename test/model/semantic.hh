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
#ifndef GECODE_TEST_MODEL_SEMANTIC_HH
#define GECODE_TEST_MODEL_SEMANTIC_HH

#include <gecode/model.hh>

#include "test/test.hh"
#ifdef GECODE_HAS_FLOAT_VARS
#include "test/float.hh"
#endif

#include <functional>
#include <string>
#include <vector>

/**
 * \brief Semantic comparison of Model postings with native Gecode
 *
 * A registration names one exported Model posting function. It supplies the
 * variable shape, a Model posting, and either a native posting or a
 * solution predicate. The harness posts it for every accepted propagation
 * level and reification mode, compiles it at O0 to O3, and requires the
 * Model solutions projected onto the shape variables to equal the reference
 * solutions. A registration with a native posting may also list
 * partial-domain probes that compare propagation strength. The harness uses
 * only the public Model API.
 *
 * Set variables are enumerated over all subsets of a small universe, as in
 * the native set tests. Float variables follow the native float tests: each
 * takes every box of a grid, from a grid value v to the next float above v.
 * Boxes whose propagation and search over the other variables do not fail
 * are the float solutions. A float
 * predicate may leave a box undecided; the Model may accept or reject it.
 */
namespace Test::Model::Semantic {

    /// Whether a posting takes a reification control
    enum class Reification {
        None, ///< Posted without control
        Modes ///< Posted with a control in RM_EQV, RM_IMP and RM_RIMP
    };

    /// Set variables, each with lower bound {} and upper bound [min,max]
    struct SetShape {
        int count = 0;
        int min = 0, max = 0;
    };

    /**
     * Float variables, each taking the boxes that start at min, min + step,
     * ... up to max. Steps that are powers of two keep the grid exact. With
     * points, the floats take the grid values themselves, which decides ties
     * that a box leaves open.
     */
    struct FloatShape {
        int count = 0;
        double min = 0, max = 0, step = 1;
        bool points = false;
    };

    /**
     * \brief The variables of one registration
     *
     * Every integer has the domain [min,max] and every Boolean {0,1}. Holes
     * and other restrictions belong in the postings or in probes. A reified
     * shape adds one control Boolean on both sides. Probes restrict
     * integers, Booleans and sets.
     */
    struct Shape {
        int ints;
        int min, max;
        int bools;
        Reification reification = Reification::None;
        SetShape sets = {};
        FloatShape floats = {};
    };

    /// One configuration a registration is posted in
    struct Posting {
        Gecode::IntPropLevel ipl;
        /// The reification mode, read only by reified registrations
        Gecode::ReifyMode mode;
    };

    /// The shape variables in the authoring model
    struct ModelVariables {
        std::vector<Gecode::IntRef> ints;
        std::vector<Gecode::BoolRef> bools;
        /// The control, valid only for a reified shape
        Gecode::BoolRef control;
        /// Return the control in \a mode
        Gecode::Model::Reify reify(Gecode::ReifyMode mode) const;
        /// Return the \a n integers from ints[\a first]
        Gecode::Model::IntExprArgs int_args(int first, int n) const;
        /// Return the \a n Booleans from bools[\a first]
        Gecode::Model::BoolExprArgs bool_args(int first, int n) const;
        /**
         * Return \a n optional integers: the values from ints[\a first] and
         * the presences from bools[\a presence]
         */
        Gecode::Model::OptionalIntExprArgs optional_int_args(int first, int presence, int n) const;
        /**
         * Return \a n optional Booleans: the values from bools[\a first] and
         * the presences from bools[\a presence]
         */
        Gecode::Model::OptionalBoolExprArgs optional_bool_args(int first, int presence, int n) const;
#ifdef GECODE_HAS_SET_VARS
        std::vector<Gecode::SetRef> sets;
        /// Return the \a n sets from sets[\a first]
        Gecode::Model::SetExprArgs set_args(int first, int n) const;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        std::vector<Gecode::FloatRef> floats;
        /// Return the \a n floats from floats[\a first]
        Gecode::Model::FloatExprArgs float_args(int first, int n) const;
#endif
    };

    /// The shape variables as variables of one Gecode space
    struct NativeVariables {
        Gecode::IntVarArgs ints;
        Gecode::BoolVarArgs bools;
        /// The control, meaningful only for a reified shape
        Gecode::BoolVar control;
        /// Return the control in \a mode
        Gecode::Reify reify(Gecode::ReifyMode mode) const;
        /// Return the \a n integers from ints[\a first]
        Gecode::IntVarArgs int_args(int first, int n) const;
        /// Return the \a n Booleans from bools[\a first]
        Gecode::BoolVarArgs bool_args(int first, int n) const;
#ifdef GECODE_HAS_SET_VARS
        Gecode::SetVarArgs sets;
        /// Return the \a n sets from sets[\a first]
        Gecode::SetVarArgs set_args(int first, int n) const;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        Gecode::FloatVarArgs floats;
        /// Return the \a n floats from floats[\a first]
        Gecode::FloatVarArgs float_args(int first, int n) const;
#endif
    };

    /// The values of the shape variables in one solution
    struct Assignment {
        std::vector<int> ints;
        std::vector<int> bools;
        /// The value of the control; 0 for an unreified shape
        int control = 0;
        /// The elements of each set, in increasing order
        std::vector<std::vector<int>> sets;
        /// The lower end of the box of each float
        std::vector<double> floats;
        /// Whether each float is the point floats[i] rather than a box
        bool float_points = false;
#ifdef GECODE_HAS_FLOAT_VARS
        /// Return the box of float \a i
        Gecode::FloatVal box(int i) const;
#endif
    };
    /// Order assignments lexicographically by integers, Booleans and control
    bool operator<(const Assignment& a, const Assignment& b);
    /// Whether \a a and \a b assign the same values
    bool operator==(const Assignment& a, const Assignment& b);

    /// The bounds a probe restricts a set to: it includes glb and lies in lub
    struct SetBounds {
        Gecode::IntSet glb, lub;
    };

    /**
     * \brief Partial domains applied before propagation
     *
     * Entry \a i restricts shape variable \a i; variables beyond the listed
     * entries keep their shape domains. The harness applies the probe to both
     * roots with native dom and rel postings, then propagates both. A set is
     * compared by its upper bound, the universe values outside its lower
     * bound, and its cardinality range, so a stronger root has smaller lists.
     */
    struct Probe {
        std::vector<Gecode::IntSet> ints;
        std::vector<Gecode::IntSet> bools;
        std::vector<SetBounds> sets;
    };

    /// Propagation probes of a native registration
    struct Propagation {
        std::vector<Probe> probes;
        /**
         * Levels that the probes must tell apart natively: every pair of
         * listed levels needs a probe with different native domains.
         */
        std::vector<Gecode::IntPropLevel> distinguished;
    };

    /// Post a registration in the authoring model
    using ModelPost = std::function<void(Gecode::Model&, const ModelVariables&, const Posting&)>;
    /// Post a registration natively
    using NativePost = std::function<void(Gecode::Space&, const NativeVariables&, const Posting&)>;
    /**
     * Whether an assignment satisfies the unreified constraint; the harness
     * applies the reification mode with the control.
     */
    using Predicate = std::function<bool(const Assignment&)>;
#ifdef GECODE_HAS_FLOAT_VARS
    /**
     * Whether the float boxes of an assignment satisfy the unreified
     * constraint, decided as the native float tests decide it: MT_MAYBE
     * leaves the assignment undecided.
     */
    using BoxPredicate = std::function<::Test::Float::MaybeType(const Assignment&)>;
#endif

    /// The reference solutions of one configuration
    struct Reference {
        /// The sorted, distinct solutions
        std::vector<Assignment> solutions;
        /// The sorted assignments that the Model may accept or reject
        std::vector<Assignment> undecided;
    };

    /// Return IPL_DEF, IPL_VAL, IPL_BND and IPL_DOM
    std::vector<Gecode::IntPropLevel> all_levels();
    /// Return IPL_DEF alone, for postings without a propagation level
    std::vector<Gecode::IntPropLevel> default_level();
    /// Return the six integer relations
    std::vector<Gecode::IntRelType> all_relations();
    /// Return the name of \a irt without its IRT_ prefix, for test names
    std::string relation_name(Gecode::IntRelType irt);
    /// Return the name of \a op without its BOT_ prefix, for test names
    std::string operation_name(Gecode::BoolOpType op);
    /// Whether \a a and \a b are in relation \a irt
    bool holds(int a, Gecode::IntRelType irt, int b);
    /// Return the \a n values from \a values[\a first]
    std::vector<int> slice(const std::vector<int>& values, int first, int n);

    /**
     * \brief Base class of semantic registrations
     *
     * The test name is "Model::Semantic::" followed by \a name. The
     * \a signature is the coverage key of the posting function, in the
     * normalized form of the coverage scanner; several registrations may share
     * one signature. The registration is posted once for every level in
     * \a levels and every reification mode of its shape.
     */
    class Test : public ::Test::Base {
    public:
        Test(const std::string& name, std::string signature, Shape shape, ModelPost post,
             std::vector<Gecode::IntPropLevel> levels);
        /// Return the coverage key of the posting function
        const std::string& signature() const;
        /// Compare every configuration and report each mismatch
        bool run() override;

    protected:
        /// Return the solutions that \a posting must have
        virtual Reference expected_solutions(const Posting& posting) const = 0;
        /**
         * Compare the propagation of \a compiled, compiled at \a level, with
         * the reference; the base class compares nothing.
         */
        virtual bool check_propagation(Gecode::ModelCompileLevel level, const Posting& posting,
                                       const Gecode::CompiledModel& compiled, const ModelVariables& variables) const;
        /// Return the shape
        const Shape& shape() const;
        /// Return the reification modes the shape is posted in
        std::vector<Gecode::ReifyMode> modes() const;
        /// Describe the configuration \a posting for a report
        std::string describe(const Posting& posting) const;
        /// Describe the configuration \a posting at \a level for a report
        std::string describe(Gecode::ModelCompileLevel level, const Posting& posting) const;
        /// Log \a problem in the configuration \a configuration and return false
        bool fail(const std::string& configuration, const std::string& problem) const;

    private:
        std::string _signature;
        Shape _shape;
        ModelPost _post;
        std::vector<Gecode::IntPropLevel> _levels;
        /// Compare \a posting at every compile level
        bool check_posting(const Posting& posting) const;
    };

    /// A registration with a native reference posting
    class NativeTest : public Test {
    public:
        NativeTest(const std::string& name, std::string signature, Shape shape, ModelPost post, NativePost native,
                   std::vector<Gecode::IntPropLevel> levels = all_levels(), Propagation propagation = {});
        /// Compare solutions and probes, and check the probes themselves
        bool run() override;

    protected:
        Reference expected_solutions(const Posting& posting) const override;
        /**
         * At O0 the Model root's domains after each probe equal the native
         * root's; at higher levels they are no weaker.
         */
        bool check_propagation(Gecode::ModelCompileLevel level, const Posting& posting,
                               const Gecode::CompiledModel& compiled, const ModelVariables& variables) const override;

    private:
        NativePost _native;
        Propagation _propagation;
        /// Whether every probe lists no more variables than the shape
        bool probes_fit() const;
        /// Whether some probe gives different native domains at \a a and \a b
        bool probes_separate(Gecode::IntPropLevel a, Gecode::IntPropLevel b) const;
        /// Whether the probes fit the shape and separate the distinguished levels
        bool probes_are_valid() const;
    };

    /// Whether an assignment satisfies a predicate
    enum class Truth {
        False,    ///< It does not
        True,     ///< It does
        Undecided ///< The float boxes cannot tell
    };

    /// A registration with a solution predicate and no propagation comparison
    class PredicateTest : public Test {
    public:
        PredicateTest(const std::string& name, std::string signature, Shape shape, ModelPost post, Predicate predicate,
                      std::vector<Gecode::IntPropLevel> levels = all_levels());
#ifdef GECODE_HAS_FLOAT_VARS
        PredicateTest(const std::string& name, std::string signature, Shape shape, ModelPost post,
                      BoxPredicate predicate, std::vector<Gecode::IntPropLevel> levels = default_level());
#endif

    protected:
        Reference expected_solutions(const Posting& posting) const override;

    private:
        std::function<Truth(const Assignment&)> _predicate;
    };

} // namespace Test::Model::Semantic

#endif

// STATISTICS: test-model
