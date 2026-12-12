/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *     Guido Tack <tack@gecode.dev>
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Contributing authors:
 *     Filip Konvicka <filip.konvicka@logis.cz>
 *     Kris Coester <kris.coester@sap.com>
 *     Alexander Shepil <alexander.shepil@sap.com>
 *     Samuel Gagnon <samuel.gagnon92@gmail.com>
 *
 *  Copyright:
 *     Christian Schulte, 2002
 *     Guido Tack, 2003
 *     Mikael Zayenz Lagerkvist, 2006, 2026
 *     Kris Coester, 2024
 *     Alexander Shepil, 2024
 *     LOGIS, s.r.o., 2009
 *     Samuel Gagnon, 2018
 *
 *  Bugfixes provided by:
 *     Alexander Samoilov <alexander_samoilov@yahoo.com>
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment:
 *     http://www.gecode.dev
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
 *
 */

#include <algorithm>
#include <atomic>
#include <iostream>

namespace Gecode {

    /// Result of comparing two solutions according to their objectives
    enum class SpaceComparison {
        Better,      ///< The receiver has a better objective
        Equivalent,  ///< Both objectives are equivalent
        Worse,       ///< The receiver has a worse objective
        Incomparable ///< Neither objective dominates the other
    };

    /// Result of checking whether a solved space is a solution
    enum class SolutionCheck {
        Accept, ///< The space is a solution
        Reject, ///< The space is not a solution
        Stopped ///< The check was stopped before it decided
    };

    /// Optimization direction
    enum class Sense {
        Minimize, ///< Smaller objective values are better
        Maximize  ///< Larger objective values are better
    };

    /// Compare objective value \a x with \a y for direction \a s
    forceinline SpaceComparison
    compare_int(int x, int y, Sense s) {
        if (x == y)
            return SpaceComparison::Equivalent;
        return ((x < y) == (s == Sense::Minimize)) ? SpaceComparison::Better : SpaceComparison::Worse;
    }

    class Space;

    /**
     * \defgroup TaskVarMEPC Generic modification events and propagation conditions
     *
     * Predefined modification events must be taken into account
     * by variable types.
     * \ingroup TaskVar
     */
    //@{
    /// Type for modification events
    using ModEvent = int;

    /// Generic modification event: failed variable
    const ModEvent ME_GEN_FAILED = -1;
    /// Generic modification event: no modification
    const ModEvent ME_GEN_NONE = 0;
    /// Generic modification event: variable is assigned a value
    const ModEvent ME_GEN_ASSIGNED = 1;

    /// Type for propagation conditions
    using PropCond = int;
    /// Propagation condition to be ignored (convenience)
    const PropCond PC_GEN_NONE = -1;
    /// Propagation condition for an assigned variable
    const PropCond PC_GEN_ASSIGNED = 0;
    //@}

    /**
     * \brief Modification event deltas
     *
     * Modification event deltas are used by propagators. A
     * propagator stores a modification event for each variable type.
     * They can be accessed through a variable or a view from a given
     * propagator. They can be constructed from a given modevent by
     * a variable or view.
     * \ingroup TaskActor
     */
    using ModEventDelta = int;

} // namespace Gecode

#include <gecode/kernel/var-type.hpp>

namespace Gecode {

    /// Configuration class for variable implementations without index structure
    class NoIdxVarImpConf {
    public:
        /// Index for update
        static const int idx_c = -1;
        /// Index for disposal
        static const int idx_d = -1;
        /// Maximal propagation condition
        static const PropCond pc_max = PC_GEN_ASSIGNED;
        /// Freely available bits
        static const int free_bits = 0;
        /// Start of bits for modification event delta
        static const int med_fst = 0;
        /// End of bits for modification event delta
        static const int med_lst = 0;
        /// Bitmask for modification event delta
        static const int med_mask = 0;
        /// Combine modification events \a me1 and \a me2
        static Gecode::ModEvent me_combine(ModEvent me1, ModEvent me2);
        /// Update modification even delta \a med by \a me, return true on change
        static bool med_update(ModEventDelta& med, ModEvent me);
    };

    forceinline ModEvent
    NoIdxVarImpConf::me_combine(ModEvent, ModEvent) {
        GECODE_NEVER;
        return 0;
    }
    forceinline bool
    NoIdxVarImpConf::med_update(ModEventDelta&, ModEvent) {
        GECODE_NEVER;
        return false;
    }

    /*
     * These are the classes of interest
     *
     */
    class ActorLink;
    class Actor;
    class Propagator;
    class SubscribedPropagators;
    class LocalObject;
    class Advisor;
    class AFC;
    class Choice;
    class Brancher;
    class Group;
    class PropagatorGroup;
    class BrancherGroup;
    class PostInfo;
    class ViewTraceInfo;
    class PropagateTraceInfo;
    class CommitTraceInfo;
    class PostTraceInfo;
    class TraceRecorder;
    class TraceFilter;
    class Tracer;

    template <class A>
    class Council;
    template <class A>
    class Advisors;
    template <class VIC>
    class VarImp;

    /*
     * Variable implementations
     *
     */

    /**
     * \brief Base-class for variable implementations
     *
     * Serves as base-class that can be used without having to know any
     * template arguments.
     * \ingroup TaskVar
     */
    class VarImpBase {};

    /**
     * \brief Base class for %Variable type disposer
     *
     * Controls disposal of variable implementations.
     * \ingroup TaskVar
     */
    class GECODE_VTABLE_EXPORT VarImpDisposerBase {
    public:
        /// Dispose list of variable implementations starting at \a x
        GECODE_KERNEL_EXPORT virtual void dispose(Space& home, VarImpBase* x);
        /// Destructor (not used)
        GECODE_KERNEL_EXPORT virtual ~VarImpDisposerBase();
    };

    /**
     * \brief %Variable implementation disposer
     *
     * Controls disposal of variable implementations.
     * \ingroup TaskVar
     */
    template <class VarImp>
    class VarImpDisposer : public VarImpDisposerBase {
    public:
        /// Constructor (registers disposer with kernel)
        VarImpDisposer();
        /// Dispose list of variable implementations starting at \a x
        void dispose(Space& home, VarImpBase* x) override;
    };

    /// Generic domain change information to be supplied to advisors
    class Delta {
        template <class VIC>
        friend class VarImp;

    private:
        /// Modification event
        ModEvent me;
    };

    /**
     * \brief Base-class for variable implementations
     *
     * Implements variable implementation for variable implementation
     * configuration of type \a VIC.
     * \ingroup TaskVar
     */
    template <class VIC>
    class VarImp : public VarImpBase {
        friend class Space;
        friend class Propagator;
        template <class VarImp>
        friend class VarImpDisposer;
        friend class SubscribedPropagators;

    private:
        union {
            /**
             * \brief Subscribed actors
             *
             * The base pointer of the array of subscribed actors.
             *
             * This pointer must be first to avoid padding on 64 bit machines.
             */
            ActorLink** base;
            /**
             * \brief Forwarding pointer
             *
             * During cloning, this is used as the forwarding pointer for the
             * variable. The original value is saved in the copy and restored after
             * cloning.
             *
             */
            VarImp<VIC>* fwd;
        } b;

        /// Index for update
        static const int idx_c = VIC::idx_c;
        /// Index for disposal
        static const int idx_d = VIC::idx_d;
        /// Number of freely available bits
        static const int free_bits = VIC::free_bits;
        /// Number of used subscription entries
        unsigned int entries;
        /// Number of free subscription entries
        unsigned int free_and_bits;
        /// Maximal propagation condition
        static const Gecode::PropCond pc_max = VIC::pc_max;
#ifdef GECODE_HAS_CBS
        /// Unique id for variable
        const unsigned var_id;
#endif

        union {
            /**
             * \brief Indices of subscribed actors
             *
             * The entries from base[0] to base[idx[pc_max]] are propagators,
             * where the entries between base[idx[pc-1]] and base[idx[pc]] are
             * the propagators that have subscribed with propagation condition pc.
             *
             * The entries between base[idx[pc_max]] and base[idx[pc_max+1]] are the
             * advisors subscribed to the variable implementation.
             */
            unsigned int idx[pc_max + 1];
            /// During cloning, points to the next copied variable
            VarImp<VIC>* next;
        } u;

        /// Return subscribed actor at index \a pc
        ActorLink** actor(PropCond pc);
        /// Return subscribed actor at index \a pc, where \a pc is non-zero
        ActorLink** actor_non_zero(PropCond pc);
        /// Return reference to index \a pc, where \a pc is non-zero
        unsigned int& idx(PropCond pc);
        /// Return index \a pc, where \a pc is non-zero
        unsigned int idx(PropCond pc) const;

        /**
         * \brief Update copied variable \a x
         *
         * The argument \a sub gives the memory area where subscriptions are
         * to be stored.
         */
        void update(VarImp* x, ActorLink**& sub);
        /**
         * \brief Update all copied variables of this type
         *
         * The argument \a sub gives the memory area where subscriptions are
         * to be stored.
         */
        static void update(Space& home, ActorLink**& sub);
        /// Recover copied variables after failed clone construction
        static void recover(Space& home, ActorLink**& sub);

        /// Enter propagator to subscription array
        void enter(Space& home, Propagator* p, PropCond pc);
        /// Enter possibly marked advisor to subscription array
        void enter(Space& home, ActorLink* a);
        /// Resize subscription array
        void resize(Space& home);
        /// Remove propagator from subscription array
        void remove(Space& home, Propagator* p, PropCond pc);
        /// Remove possibly marked advisor from subscription array
        void remove(Space& home, ActorLink* a);

    protected:
        /// Cancel all subscriptions when variable implementation is assigned
        void cancel(Space& home);
        /**
         * \brief Run advisors when variable implementation has been modified with modification event \a me and domain change \a d
         *
         * Returns false if an advisor has failed.
         */
        bool advise(Space& home, ModEvent me, Delta& d);

    private:
        /// Run advisors as advise() does, in a space with non-failing propagators
        GECODE_NOINLINE bool advise_non_failing(Space& home, ModEvent me, Delta& d);
        /// Run advisors to be run on failure
        void _fail(Space& home);

    protected:
        /// Run advisors to be run on failure and returns ME_GEN_FAILED
        ModEvent fail(Space& home);
#ifdef GECODE_HAS_VAR_DISPOSE
        /// Return reference to variables (dispose)
        static VarImp<VIC>* vars_d(Space& home);
        /// %Set reference to variables (dispose)
        static void vars_d(Space& home, VarImp<VIC>* x);
#endif

    public:
        /// Creation
        VarImp(Space& home);
        /// Creation of static instances
        VarImp();

#ifdef GECODE_HAS_CBS
        /// Return variable id
        unsigned int id() const;
#endif

        /// \name Dependencies
        //@{
        /** \brief Subscribe propagator \a p with propagation condition \a pc
         *
         * In case \a schedule is false, the propagator is just subscribed but
         * not scheduled for execution (this must be used when creating
         * subscriptions during propagation).
         *
         * In case the variable is assigned (that is, \a assigned is
         * true), the subscribing propagator is scheduled for execution.
         * Otherwise, the propagator subscribes and is scheduled for execution
         * with modification event \a me provided that \a pc is different
         * from \a PC_GEN_ASSIGNED.
         */
        void subscribe(Space& home, Propagator& p, PropCond pc, bool assigned, ModEvent me, bool schedule);
        /// Cancel subscription of propagator \a p with propagation condition \a pc
        void cancel(Space& home, Propagator& p, PropCond pc);
        /** \brief Subscribe advisor \a a to variable
         *
         * The advisor \a a is only subscribed if \a assigned is false.
         *
         * If \a fail is true, the advisor \a a is also run when a variable
         * operation triggers failure. This feature is undocumented.
         *
         */
        void subscribe(Space& home, Advisor& a, bool assigned, bool fail);
        /// Cancel subscription of advisor \a a
        void cancel(Space& home, Advisor& a, bool fail);

        /**
         * \brief Return degree (number of subscribed propagators and advisors)
         *
         * Note that the degree of a variable implementation is not available
         * during cloning.
         */
        unsigned int degree() const;
        /**
         * \brief Return accumulated failure count (plus degree)
         *
         * Note that the accumulated failure count of a variable implementation
         * is not available during cloning.
         */
        double afc() const;
        //@}

        /// \name Cloning variables
        //@{
        /// Constructor for cloning
        VarImp(Space& home, VarImp& x);
        /// Is variable already copied
        bool copied() const;
        /// Use forward pointer if variable already copied
        VarImp* forward() const;
        /// Return next copied variable
        VarImp* next() const;
        //@}

        /// \name Variable implementation-dependent propagator support
        //@{
        /**
         * \brief Schedule propagator \a p with modification event \a me
         *
         * If \a force is true, the propagator is re-scheduled (including
         * cost computation) even though its modification event delta has
         * not changed.
         */
        static void schedule(Space& home, Propagator& p, ModEvent me, bool force = false);
        /**
         * \brief Schedule propagator \a p
         *
         * Schedules a propagator for propagation condition \a pc and
         * modification event \a me. If the variable is assigned,
         * the appropriate modification event is used for scheduling.
         */
        static void reschedule(Space& home, Propagator& p, PropCond pc, bool assigned, ModEvent me);
        /// Project modification event for this variable type from \a med
        static ModEvent me(const ModEventDelta& med);
        /// Translate modification event \a me into modification event delta
        static ModEventDelta med(ModEvent me);
        /// Combine modifications events \a me1 and \a me2
        static ModEvent me_combine(ModEvent me1, ModEvent me2);
        //@}

        /// \name Delta information for advisors
        //@{
        /// Return modification event
        static ModEvent modevent(const Delta& d);
        //@}

        /// \name Bit management
        //@{
        /// Provide access to free bits
        unsigned int bits() const;
        /// Provide access to free bits
        unsigned int& bits();
        //@}

    protected:
        /// Schedule subscribed propagators
        void schedule(Space& home, PropCond pc1, PropCond pc2, ModEvent me);

    public:
        /// \name Memory management
        //@{
        /// Allocate memory from space
        static void* operator new(size_t, Space&);
        /// Return memory to space
        static void operator delete(void*, Space&);
        /// Needed for exceptions
        static void operator delete(void*);
        //@}
    };

    /**
     * \defgroup TaskActorStatus Status of constraint propagation and branching commit
     * Note that the enum values starting with a double underscore should not
     * be used directly. Instead, use the provided functions with the same
     * name without leading underscores.
     *
     * \ingroup TaskActor
     */
    enum class ExecStatus {
        ES_SUBSUMED_ = -2,  ///< Internal: propagator is subsumed, do not use
        ES_FAILED = -1,     ///< Execution has resulted in failure
        ES_NOFIX = 0,       ///< Propagation has not computed fixpoint
        ES_OK = 0,          ///< Execution is okay
        ES_FIX = 1,         ///< Propagation has computed fixpoint
        ES_NOFIX_FORCE = 2, ///< Advisor forces rescheduling of propagator
        ES_PARTIAL_ = 2     ///< Internal: propagator has computed partial fixpoint, do not use
    };
    using enum ExecStatus;

    /**
     * \brief Propagation cost
     * \ingroup TaskActor
     */
    class PropCost {
        friend class Space;

    public:
        /**
         * \brief The actual cost values that are used
         *
         * Each value is the index of a propagator queue, and higher queues
         * run first. Value 1 is reserved for non-failing propagators, which
         * run after ordinary propagators and before recording.
         */
        enum class ActualCost {
            AC_RECORD = 0,       ///< Reserved for recording information
            AC_CRAZY_LO = 2,     ///< Exponential complexity, cheap
            AC_CRAZY_HI = 2,     ///< Exponential complexity, expensive
            AC_CUBIC_LO = 2,     ///< Cubic complexity, cheap
            AC_CUBIC_HI = 2,     ///< Cubic complexity, expensive
            AC_QUADRATIC_LO = 3, ///< Quadratic complexity, cheap
            AC_QUADRATIC_HI = 3, ///< Quadratic complexity, expensive
            AC_LINEAR_HI = 4,    ///< Linear complexity, expensive
            AC_LINEAR_LO = 5,    ///< Linear complexity, cheap
            AC_TERNARY_HI = 5,   ///< Three variables, expensive
            AC_BINARY_HI = 6,    ///< Two variables, expensive
            AC_TERNARY_LO = 6,   ///< Three variables, cheap
            AC_BINARY_LO = 7,    ///< Two variables, cheap
            AC_UNARY_LO = 7,     ///< Only single variable, cheap
            AC_UNARY_HI = 7,     ///< Only single variable, expensive
            AC_MAX = 7           ///< Maximal cost value
        };
        using enum ActualCost;
        /// Actual cost
        ActualCost ac;

        /// Propagation cost modifier
        enum class Mod {
            LO, ///< Cheap
            HI  ///< Expensive
        };
        using enum Mod;

    private:
        /// Compute dynamic cost for cost \a lo, expensive cost \a hi, and size measure \a n
        static PropCost cost(Mod m, ActualCost lo, ActualCost hi, unsigned int n);
        /// Constructor for automatic coercion of \a ac
        PropCost(ActualCost ac);

    public:
        /// For recording information (no propagation allowed)
        static PropCost record();
        /// Exponential complexity for modifier \a m and size measure \a n
        static PropCost crazy(PropCost::Mod m, unsigned int n);
        /// Exponential complexity for modifier \a m and size measure \a n
        static PropCost crazy(PropCost::Mod m, int n);
        /// Cubic complexity for modifier \a m and size measure \a n
        static PropCost cubic(PropCost::Mod m, unsigned int n);
        /// Cubic complexity for modifier \a m and size measure \a n
        static PropCost cubic(PropCost::Mod m, int n);
        /// Quadratic complexity for modifier \a m and size measure \a n
        static PropCost quadratic(PropCost::Mod m, unsigned int n);
        /// Quadratic complexity for modifier \a m and size measure \a n
        static PropCost quadratic(PropCost::Mod m, int n);
        /// Linear complexity for modifier \a pcm and size measure \a n
        static PropCost linear(PropCost::Mod m, unsigned int n);
        /// Linear complexity for modifier \a pcm and size measure \a n
        static PropCost linear(PropCost::Mod m, int n);
        /// Three variables for modifier \a pcm
        static PropCost ternary(PropCost::Mod m);
        /// Two variables for modifier \a pcm
        static PropCost binary(PropCost::Mod m);
        /// Single variable for modifier \a pcm
        static PropCost unary(PropCost::Mod m);
    };

    /**
     * \brief Actor properties
     * \ingroup TaskActor
     */
    enum class ActorProperty {
        /**
         * \brief Actor must always be disposed
         *
         * Normally, a propagator will not be disposed if its home space
         * is deleted. However, if an actor uses external resources,
         * this property can be used to make sure that the actor
         * will always be disposed.
         */
        AP_DISPOSE = (1 << 0),
        /**
         * Propagator is only weakly monotonic, that is, the propagator
         * is only monotonic on assignments.
         *
         */
        AP_WEAKLY = (1 << 1),
        /**
         * A propagator is in fact implementing a view trace recorder.
         *
         */
        AP_VIEW_TRACE = (1 << 2),
        /**
         * A propagator is in fact implementing a trace recorder.
         *
         */
        AP_TRACE = (1 << 3)
    };
    using enum ActorProperty;

    /**
     * \brief Double-linked list for actors
     *
     * Used to maintain which actors belong to a space and also
     * (for propagators) to organize actors in the queue of
     * waiting propagators.
     */
    class ActorLink {
        friend class Actor;
        friend class Propagator;
        friend class Advisor;
        friend class Brancher;
        friend class LocalObject;
        friend class Space;
        template <class VIC>
        friend class VarImp;

    private:
        ActorLink* _next;
        ActorLink* _prev;

    public:
        //@{
        /// Routines for double-linked list
        ActorLink* prev() const;
        void prev(ActorLink*);
        ActorLink* next() const;
        void next(ActorLink*);
        ActorLink** next_ref();
        //@}

        /// Initialize links (self-linked)
        void init();
        /// Remove from predecessor and successor
        void unlink();
        /// Insert \a al directly after this
        void head(ActorLink* al);
        /// Insert \a al directly before this
        void tail(ActorLink* al);
        /// Test whether actor link is empty (points to itself)
        bool empty() const;
        /// Static cast for a non-null pointer (to give a hint to optimizer)
        template <class T>
        static ActorLink* cast(T* a);
        /// Static cast for a non-null pointer (to give a hint to optimizer)
        template <class T>
        static const ActorLink* cast(const T* a);
    };

    /**
     * \brief Base-class for both propagators and branchers
     * \ingroup TaskActor
     */
    class GECODE_VTABLE_EXPORT Actor : private ActorLink {
        friend class ActorLink;
        friend class Space;
        friend class Propagator;
        friend class Advisor;
        friend class Brancher;
        friend class LocalObject;
        template <class VIC>
        friend class VarImp;
        template <class A>
        friend class Council;

    private:
        /// Static cast for a non-null pointer (to give a hint to optimizer)
        static Actor* cast(ActorLink* al);
        /// Static cast for a non-null pointer (to give a hint to optimizer)
        static const Actor* cast(const ActorLink* al);
        /// Static member to test against during space cloning
        GECODE_KERNEL_EXPORT static Actor* sentinel;

    public:
        /// Create copy
        virtual Actor* copy(Space& home) = 0;

        /// \name Memory management
        //@{
        /// Delete actor and return its size
        GECODE_KERNEL_EXPORT
        virtual size_t dispose(Space& home);
        /// Allocate memory from space
        static void* operator new(size_t s, Space& home);
        /// No-op for exceptions
        static void operator delete(void* p, Space& home);
        //@}

        /// To avoid warnings
        GECODE_KERNEL_EXPORT virtual ~Actor();
        /// Not used
        static void* operator new(size_t s);
        /// Not used
        static void operator delete(void* p);
    };

    class Home;

    /**
     * \brief Group baseclass for controlling actors
     * \ingroup TaskGroup
     */
    class Group {
        friend class Home;
        friend class Propagator;
        friend class Brancher;
        friend class ViewTraceInfo;
        friend class PropagateTraceInfo;
        friend class CommitTraceInfo;
        friend class PostTraceInfo;

    protected:
        /// Fake id for group of all actors
        static const unsigned int GROUPID_ALL = 0U;
        /// Pre-defined default group id
        static const unsigned int GROUPID_DEF = 1U;
        /// The maximal group number
        static const unsigned int GROUPID_MAX = UINT_MAX >> 2;
        /// The group id
        unsigned int gid;
        /// Next group id
        GECODE_KERNEL_EXPORT
        static unsigned int next;
        /// Mutex for protection
        GECODE_KERNEL_EXPORT
        static Support::Mutex m;
        /// Construct with predefined group id \a gid0
        Group(unsigned int gid0);

    public:
        /// \name Construction and access
        //@{
        /// Constructor
        GECODE_KERNEL_EXPORT
        Group();
        /// Return a unique id for the group
        unsigned int id() const;
        /// Check whether actor group \a a is included in this group
        bool in(Group a) const;
        /// Check whether this is a real group (and not just default)
        bool in() const;
        //@}
        /// Group of all actors
        GECODE_KERNEL_EXPORT
        static Group all;
        /// Group of actors not in any user-defined group
        GECODE_KERNEL_EXPORT
        static Group def;
    };

    /**
     * \brief Group of propagators
     * \ingroup TaskGroup
     */
    class PropagatorGroup : public Group {
        friend class Propagator;
        friend class ViewTraceInfo;
        friend class PropagateTraceInfo;
        friend class PostTraceInfo;

    protected:
        /// Initialize with group id \a gid
        PropagatorGroup(unsigned int gid);

    public:
        /// \name Construction
        //@{
        /// Constructor
        PropagatorGroup() = default;
        /// To augment a space argument
        Home operator()(Space& home);
        //@}
        /// \name Move propagators between groups
        //@{
        /// Move propagators from group \a g to this group
        GECODE_KERNEL_EXPORT
        PropagatorGroup& move(Space& home, PropagatorGroup g);
        /// Move propagator \a p to this group
        PropagatorGroup& move(Space& home, Propagator& p);
        /**
         * \brief Move propagator with id \a id to this group
         *
         * Throws an exception of type UnknownPropagator, if no propagator
         * with id \a id exists.
         */
        GECODE_KERNEL_EXPORT
        PropagatorGroup& move(Space& home, unsigned int id);
        //@}
        /// \name Operations on groups
        //@{
        /// Test whether this group is equal to group \a g
        bool operator==(PropagatorGroup g) const;
        /// Return number of propagators in a group
        GECODE_KERNEL_EXPORT
        unsigned int size(Space& home) const;
        /// Kill all propagators in a group
        GECODE_KERNEL_EXPORT
        void kill(Space& home);
        /**
         * \brief Disable all propagators in a group
         *
         * During propagation, disabling may take effect only from the next call
         * to Space::status().
         */
        GECODE_KERNEL_EXPORT
        void disable(Space& home);
        /**
         * \brief Enable all propagators in a group
         *
         * If \a s is true, the propagators will be scheduled for propagation
         * if needed.
         */
        GECODE_KERNEL_EXPORT
        void enable(Space& home, bool s = true);
        //@}
        /// Group of all propagators
        GECODE_KERNEL_EXPORT
        static PropagatorGroup all;
        /// Group of propagators not in any user-defined group
        GECODE_KERNEL_EXPORT
        static PropagatorGroup def;
    };

    /**
     * \brief Group of branchers
     * \ingroup TaskGroup
     */
    class BrancherGroup : public Group {
        friend class Brancher;

    protected:
        /// Initialize with group id \a gid
        BrancherGroup(unsigned int gid);

    public:
        /// \name Construction
        //@{
        /// Constructor
        BrancherGroup() = default;
        /// To augment a space argument
        Home operator()(Space& home);
        //@}
        /// \name Move branchers between groups
        //@{
        /// Move branchers from group \a g to this group
        GECODE_KERNEL_EXPORT
        BrancherGroup& move(Space& home, BrancherGroup g);
        /// Move brancher \a p to this group
        BrancherGroup& move(Space& home, Brancher& p);
        /**
         * \brief Move brancher with id \a id to this group
         *
         * Throws an exception of type UnknownBrancher, if no brancher
         * with id \a id exists.
         */
        GECODE_KERNEL_EXPORT
        BrancherGroup& move(Space& home, unsigned int id);
        //@}
        /// \name Operations on groups
        //@{
        /// Test whether this group is equal to group \a g
        bool operator==(BrancherGroup g) const;
        /// Return number of branchers in a group
        GECODE_KERNEL_EXPORT
        unsigned int size(Space& home) const;
        /// Kill all branchers in a group
        GECODE_KERNEL_EXPORT
        void kill(Space& home);
        //@}
        /// Group of all branchers
        GECODE_KERNEL_EXPORT
        static BrancherGroup all;
        /// Group of branchers not in any user-defined group
        GECODE_KERNEL_EXPORT
        static BrancherGroup def;
    };

    /**
     * \brief %Home class for posting propagators
     */
    class Home {
        friend class Propagator;
        friend class PostInfo;
        friend Home non_failing(Home home);

    private:
        /// Mark propagators posted through this home as non-failing
        void mark_non_failing();
        /// Test whether propagators posted through this home are non-failing
        bool is_non_failing() const;
        /// Return the group id together with the non-failing mark
        unsigned int propagator_gid() const;

    protected:
        /// The space where the propagator is to be posted
        Space& s;
        /// A propagator (possibly) that is currently being rewritten
        Propagator* p;
        /// A propagator group
        PropagatorGroup pg;
        /// A brancher group
        BrancherGroup bg;

    public:
        /// \name Conversion
        //@{
        /// Initialize the home with space \a s and propagator \a p and group \a g
        Home(Space& s, Propagator* p = nullptr, PropagatorGroup pg = PropagatorGroup::def,
             BrancherGroup bg = BrancherGroup::def);
        /// Copy constructor
        Home(const Home& h) = default;
        /// Homes are not assignable: a home never changes its space
        Home& operator=(const Home& h) = delete;
        /// Retrieve the space of the home
        operator Space&();
        //@}
        /// \name Extended information
        //@{
        /// Return a home extended by propagator to be rewritten
        Home operator()(Propagator& p);
        /// Return a home extended by a propagator group
        Home operator()(PropagatorGroup pg);
        /// Return a home extended by a brancher group
        Home operator()(BrancherGroup bg);
        /// Return propagator (or nullptr) for currently rewritten propagator
        Propagator* propagator() const;
        /// Return propagator group
        PropagatorGroup propagator_group() const;
        /// Return brancher group
        BrancherGroup brancher_group() const;
        //@}
        /// \name Forwarding of common space operations
        //@{
        /// Check whether the space or the active posting transaction is failed
        bool failed() const;
        /// Fail the space, or the active non-failing posting transaction locally
        void fail();
        ///  Notice actor property
        void notice(Actor& a, ActorProperty p, bool duplicate = false);
        //@}
    };

    /**
     * \brief Return a home marking newly posted propagators as non-failing
     *
     * Marked propagators run after ordinary propagation and before recording, in
     * FIFO order. If a direct domain update would fail, the propagator keeps its
     * earlier pruning and is disposed while the space continues, so dispose() must
     * cancel exactly the subscriptions it holds; indirect failures still fail the
     * space. Propagators that a running marked propagator posts are marked too.
     * The resulting pruning is order-dependent and does not prove a solution.
     *
     * Variable implementations must leave a non-empty domain after a failed tell.
     * Tells may copy their iterators, so copies must iterate independently.
     * Advisors must not fail synchronously for a dormant owner. Inside another
     * post, the outermost post decides whether a failure is local.
     */
    Home non_failing(Home home);

    /**
     * \brief View trace information
     */
    class ViewTraceInfo {
        friend class Space;
        friend class PostInfo;

    public:
        /// What is currently executing
        enum class What {
            /// A propagator is currently executing
            PROPAGATOR = 0,
            /// A brancher is executing
            BRANCHER = 1,
            /// A post function is executing
            POST = 2,
            /// Unknown
            OTHER = 3
        };
        using enum What;

    protected:
        /// Encoding a tagged pointer or a tagged group id
        Support::uptrint_t who;
        /// Record that propagator \a p is executing
        void propagator(Propagator& p);
        /// Record that brancher \a b is executing
        void brancher(Brancher& b);
        /// Record that a post function with propagator group \a g is executing
        void post(PropagatorGroup g);
        /// Record that nothing is known at this point
        void other();

    public:
        /// Return what is currently executing
        What what() const;
        /// Return currently executing propagator
        const Propagator& propagator() const;
        /// Return currently executing brancher
        const Brancher& brancher() const;
        /// Return propagator group of currently executing post function
        PropagatorGroup post() const;
    };

    /**
     * \brief Class to set group information when a post function is executed
     */
    class PostInfo {
        friend class Space;

    protected:
        /// The home space
        Space& h;
        /// The propagator group
        PropagatorGroup pg;
        /// Next free propagator id
        unsigned int pid;
        /// Enclosing view trace information
        ViewTraceInfo vti;
        /// Whether it is used nested
        bool nested;

    public:
        /// Set information
        PostInfo(Home home);
        /// Reset information
        ~PostInfo();
    };

    /**
     * \brief Propagate trace information
     */
    class PropagateTraceInfo {
        friend class Space;

    public:
        /// Propagator status
        enum class Status {
            FIX,     ///< Propagator computed fixpoint
            NOFIX,   ///< Propagator did not compute fixpoint
            FAILED,  ///< Propagator failed
            SUBSUMED ///< Propagator is subsumed
        };
        using enum Status;

    protected:
        /// Propagator id
        unsigned int i;
        /// Propagator group
        PropagatorGroup g;
        /// Propagator
        const Propagator* p;
        /// Status
        Status s;
        /// Initialize
        PropagateTraceInfo(unsigned int i, PropagatorGroup g, const Propagator* p, Status s);

    public:
        /// Return propagator identifier
        unsigned int id() const;
        /// Return propagator group
        PropagatorGroup group() const;
        /// Return pointer to non-subsumed propagator
        const Propagator* propagator() const;
        /// Return propagator status
        Status status() const;
    };

    /**
     * \brief Commit trace information
     */
    class CommitTraceInfo {
        friend class Space;

    protected:
        /// Brancher
        const Brancher& b;
        /// Choice
        const Choice& c;
        /// Alternative
        unsigned int a;
        /// Initialize
        CommitTraceInfo(const Brancher& b, const Choice& c, unsigned int a);

    public:
        /// Return brancher identifier
        unsigned int id() const;
        /// Return brancher group
        BrancherGroup group() const;
        /// Return brancher
        const Brancher& brancher() const;
        /// Return choice
        const Choice& choice() const;
        /// Return alternative
        unsigned int alternative() const;
    };

    /**
     * \brief Post trace information
     */
    class PostTraceInfo {
        friend class Space;
        friend class PostInfo;

    public:
        /// Post status
        enum class Status {
            POSTED,  ///< Propagator was posted
            FAILED,  ///< Posting failed
            SUBSUMED ///< Propagator not posted as already subsumed
        };
        using enum Status;

    protected:
        /// Propagator group
        PropagatorGroup g;
        /// Status
        Status s;
        /// Number of posted propagators
        unsigned int n;
        /// Initialize
        PostTraceInfo(PropagatorGroup g, Status s, unsigned int n);

    public:
        /// Return post status
        Status status() const;
        /// Return propagator group
        PropagatorGroup group() const;
        /// Return number of posted propagators
        unsigned int propagators() const;
    };

    /**
     * \brief Base-class for propagators
     * \ingroup TaskActor
     */
    class GECODE_VTABLE_EXPORT Propagator : public Actor {
        friend class ActorLink;
        friend class Space;
        template <class VIC>
        friend class VarImp;
        friend class Advisor;
        template <class A>
        friend class Council;
        friend class SubscribedPropagators;
        friend class PropagatorGroup;

    private:
        union {
            /// A set of modification events (used during propagation)
            ModEventDelta med;
            /// The size of the propagator (used during subsumption)
            size_t size;
            /// A list of advisors (used during cloning)
            Gecode::ActorLink* advisors;
        } u;
        /**
         * \brief Tagged pointer to propagator information
         *
         * Bit zero marks disabled propagators; bit one marks space-local
         * information, which has no accumulated failure count.
         */
        void* gpi_disabled;
        /// Static cast for a non-null pointer (to give a hint to optimizer)
        static Propagator* cast(ActorLink* al);
        /// Static cast for a non-null pointer (to give a hint to optimizer)
        static const Propagator* cast(const ActorLink* al);
        /// Whether propagator information is local to the space
        bool local_info() const;
        /// Disable propagator
        void disable(Space& home);
        /// Enable propagator
        void enable(Space& home);
        /**
         * \brief Return the group id and mark for a propagator posted in \a home
         *
         * Outside a posting transaction, a propagator posted while a
         * non-failing propagator runs is non-failing as well.
         */
        static unsigned int post_gid(Home home);

    protected:
        /// Constructor for posting
        Propagator(Home home);
        /// Constructor for cloning \a p
        Propagator(Space& home, Propagator& p);
        /// Return forwarding pointer during copying
        Propagator* fwd() const;
        /// Provide access to propagator information
        Kernel::GPI::Info& gpi();

    public:
        /// \name Propagation
        //@{
        /**
         * \brief Schedule function
         *
         * The function is executed when a propagator is enabled again.
         * Note that a propagator should be scheduled with the right
         * modification event delta and should only be scheduled if
         * it is legal to execute the propagator.
         */
        virtual void reschedule(Space& home) = 0;
        /**
         * \brief Propagation function
         *
         * The propagation function must return an execution status as
         * follows:
         *  - ES_FAILED: the propagator has detected failure
         *  - ES_NOFIX: the propagator has done propagation
         *  - ES_FIX: the propagator has done propagation and has computed
         *    a fixpoint. That is, running the propagator immediately
         *    again will do nothing.
         *
         * Apart from the above values, a propagator can return
         * the result from calling one of the functions defined by a space:
         *  - ES_SUBSUMED: the propagator is subsumed and has been already
         *    deleted.
         *  - ES_NOFIX_PARTIAL: the propagator has consumed some of its
         *    propagation events.
         *  - ES_FIX_PARTIAL: the propagator has consumed some of its
         *    propagation events and with respect to these events is
         *    at fixpoint
         * For more details, see the individual functions.
         *
         */
        virtual ExecStatus propagate(Space& home, const ModEventDelta& med) = 0;
        /// Cost function
        virtual PropCost cost(const Space& home, const ModEventDelta& med) const = 0;
        /**
         * \brief Return the modification event delta
         *
         * This function returns the modification event delta of the currently
         * executing propagator and hence can only be called within the
         * propagate function of a propagator.
         */
        ModEventDelta modevent_delta() const;
        /**
         * \brief Advise function
         *
         * The advisor is passed as argument \a a.
         *
         * A propagator must specialize this advise function, if it
         * uses advisors. The advise function must return an execution
         * status as follows:
         *  - ES_FAILED: the advisor has detected failure.
         *  - ES_FIX: the advisor's propagator (that is, this propagator)
         *    does not need to be run.
         *  - ES_NOFIX: the advisor's propagator (that is, this propagator)
         *    must be run.
         *  - ES_NOFIX_FORCE: the advisor's propagator (that is, this propagator)
         *    must be run and it must forcefully be rescheduled (including
         *    recomputation of cost).
         *
         * Apart from the above values, an advisor can return
         * the result from calling the function defined by a space:
         *  - ES_FIX_DISPOSE: the advisor's propagator does not need to be run
         *    and the advisor will be disposed.
         *  - ES_NOFIX_DISPOSE: the advisor's propagator must be run and the
         *    advisor will be disposed.
         *  - ES_NOFIX_FORCE_DISPOSE: the advisor's propagator must be run
         *    , it must forcefully be rescheduled (including recomputation
         *    of cost), and the adviser will be disposed.
         * For more details, see the function documentation.
         *
         * The delta \a d describes how the variable has been changed
         * by an operation on the advisor's variable. Typically,
         * the delta information can only be utilized by either
         * static or member functions of views as the actual delta
         * information is both domain and view dependent.
         *
         * An override can convert \a a to its own advisor class with
         * down_cast.
         *
         */
        GECODE_KERNEL_EXPORT
        virtual ExecStatus advise(Space& home, Advisor& a, const Delta& d);
        /// Run advisor \a a to be run on failure in failed space
        GECODE_KERNEL_EXPORT
        virtual void advise(Space& home, Advisor& a);
        //@}
        /// \name Information
        //@{
        /// Return the accumulated failure count
        double afc() const;
        //@}
#ifdef GECODE_HAS_CBS
        /// \name Marginal distribution
        //@{
        /**
         * \brief Solution distribution
         *
         * Computes the marginal distribution for every variable and value in the
         * propagator. A callback is used to transmit each result.
         */
        /// Signature for function transmitting marginal distributions
        using SendMarginal = std::function<void(unsigned int prop_id, unsigned int var_id, int val, double dens)>;
        virtual void solution_distribution(Space& home, const SendMarginal& send) const;
        /**
         * \brief Sum of variable cardinalities
         *
         * \param size   Sum of variable cardinalities
         * \param size_b Sum of variable cardinalities for subset involved
         *               in branching decisions
         */
        /// Signature for function testing if variables are candidates to branching decisions
        using InDecision = std::function<bool(unsigned int var_id)>;
        virtual void domain_size_sum(const InDecision& in, unsigned int& size, unsigned int& size_b) const;
        //@}
#endif
        /// \name Id and group support
        //@{
        /// Return propagator id
        unsigned int id() const;
        /// Return group propagator belongs to
        PropagatorGroup group() const;
        /// Add propagator to group \a g
        void group(PropagatorGroup g);
        /// Whether propagator is currently disabled
        bool disabled() const;
        //@}
    };

    /**
     * \brief %Council of advisors
     *
     * If a propagator uses advisors, it must maintain its advisors
     * through a council.
     * \ingroup TaskActor
     */
    template <class A>
    class Council {
        friend class Advisor;
        friend class Advisors<A>;

    private:
        /// Starting point for a linked list of advisors
        mutable ActorLink* advisors;

    public:
        /// Default constructor
        Council() = default;
        /// Construct advisor council
        Council(Space& home);
        /// Test whether council has advisor left
        bool empty() const;
        /// Update during cloning (copies all advisors)
        void update(Space& home, Council<A>& c);
        /// Dispose council
        void dispose(Space& home);
    };

    /**
     * \brief Class to iterate over advisors of a council
     * \ingroup TaskActor
     */
    template <class A>
    class Advisors {
    private:
        /// The current advisor
        ActorLink* a;

    public:
        /// Initialize
        Advisors(const Council<A>& c);
        /// Test whether there advisors left
        bool operator()() const;
        /// Move iterator to next advisor
        void operator++();
        /// Return advisor
        A& advisor() const;
    };

    /**
     * \brief Base-class for advisors
     *
     * Advisors are typically subclassed for each propagator that
     * wants to use advisors. The actual member function that
     * is executed when a variable is changed, must be implemented
     * by the advisor's propagator.
     *
     * \ingroup TaskActor
     */
    class Advisor : private ActorLink {
        template <class VIC>
        friend class VarImp;
        template <class A>
        friend class Council;
        template <class A>
        friend class Advisors;
        friend class SubscribedPropagators;

    private:
        /// Is the advisor disposed?
        bool disposed() const;
        /// Static cast
        static Advisor* cast(ActorLink* al);
        /// Static cast
        static const Advisor* cast(const ActorLink* al);
        /// Cast to actor link
        static ActorLink* link(Advisor& a);

    protected:
        /// Return the advisor's propagator
        Propagator& propagator() const;

    public:
        /// Constructor for creation
        template <class A>
        Advisor(Space& home, Propagator& p, Council<A>& c);
        /// Copying constructor
        Advisor(Space& home, Advisor& a);
        /// Provide access to view trace information
        const ViewTraceInfo& operator()(const Space& home) const;

        /// \name Memory management
        //@{
        /// Dispose the advisor
        template <class A>
        void dispose(Space& home, Council<A>& c);
        /// Allocate memory from space
        static void* operator new(size_t s, Space& home);
        /// No-op for exceptions
        static void operator delete(void* p, Space& home);
        //@}
        /// Not used
        static void* operator new(size_t s) = delete;

    private:
#ifndef __GNUC__
        /// Not used (uses dispose instead)
        static void operator delete(void* p);
#endif
    };

    /**
     * \brief No-good literal recorded during search
     *
     */
    class GECODE_VTABLE_EXPORT NGL {
    private:
        /// Combines pointer to next literal and mark whether it is a leaf
        void* nl;

    public:
        /// The status of a no-good literal
        enum class Status {
            FAILED,   ///< The literal is failed
            SUBSUMED, ///< The literal is subsumed
            NONE      ///< The literal is neither failed nor subsumed
        };
        using enum Status;
        /// Constructor for creation
        NGL();
        /// Constructor for creation
        NGL(Space& home);
        /// Constructor for cloning \a ngl
        NGL(Space& home, NGL& ngl);
        /// Subscribe propagator \a p to all views of the no-good literal
        virtual void subscribe(Space& home, Propagator& p) = 0;
        /// Cancel propagator \a p from all views of the no-good literal
        virtual void cancel(Space& home, Propagator& p) = 0;
        /// Schedule propagator \a p for all views of the no-good literal
        virtual void reschedule(Space& home, Propagator& p) = 0;
        /// Test the status of the no-good literal
        virtual NGL::Status status(const Space& home) const = 0;
        /// Propagate the negation of the no-good literal
        virtual ExecStatus prune(Space& home) = 0;
        /// Create copy
        virtual NGL* copy(Space& home) = 0;
        /// Whether dispose must always be called (returns false)
        GECODE_KERNEL_EXPORT
        virtual bool notice() const;
        /// Dispose
        virtual size_t dispose(Space& home);
        /// \name Internal management routines
        //@{
        /// Test whether literal is a leaf
        bool leaf() const;
        /// Return pointer to next literal
        NGL* next() const;
        /// Mark literal as leaf or not
        void leaf(bool l);
        /// %Set pointer to next literal
        void next(NGL* n);
        /// Add node \a n and mark it as leaf \a l and return \a n
        NGL* add(NGL* n, bool l);
        //@}
        /// \name Memory management
        //@{
        /// Allocate memory from space
        static void* operator new(size_t s, Space& home);
        /// Return memory to space
        static void operator delete(void* s, Space& home);
        /// Needed for exceptions
        static void operator delete(void* p);
        //@}

        /// To avoid warnings
        GECODE_KERNEL_EXPORT virtual ~NGL();
        /// Not used
        static void* operator new(size_t s);
    };

    /**
     * \brief %Choice for performing commit
     *
     * Must be refined by inheritance such that the information stored
     * inside a choice is sufficient to redo a commit performed by a
     * particular brancher.
     *
     * \ingroup TaskActor
     */
    class GECODE_VTABLE_EXPORT Choice : public HeapAllocated {
        friend class Space;

    private:
        unsigned int bid; ///< Identity to match creating brancher
        unsigned int alt; ///< Number of alternatives

        /// Return id of the creating brancher
        unsigned int id() const;

    protected:
        /// Initialize for particular brancher \a b and alternatives \a a
        Choice(const Brancher& b, unsigned int a);

    public:
        /// Return number of alternatives
        unsigned int alternatives() const;
        /// Destructor
        GECODE_KERNEL_EXPORT virtual ~Choice();
        /// Archive into \a e
        GECODE_KERNEL_EXPORT
        virtual void archive(Archive& e) const;
        /**
         * \brief Note that alternative \a a of this choice failed
         *
         * Called when the space fails after committing to \a a and
         * propagating. The default does nothing; branchers that learn from
         * failures override it. Must not throw; may be called concurrently
         * from several threads. Whether and for which alternatives it is
         * called depends on the search engine; not all engines call it.
         */
        GECODE_KERNEL_EXPORT
        virtual void alternative_failed(unsigned int a) const noexcept;
    };

    /**
     * \brief Base-class for branchers
     *
     * Note that branchers cannot be created inside a propagator
     * (no idea why one would like to do that anyway). If you do that
     * the system will explode in a truly interesting way.
     *
     * \ingroup TaskActor
     */
    class GECODE_VTABLE_EXPORT Brancher : public Actor {
        friend class ActorLink;
        friend class Space;
        friend class Choice;

    private:
        /// Unique brancher identity
        unsigned int bid;
        /// Group id
        unsigned int gid;
        /// Static cast for a non-null pointer (to give a hint to optimizer)
        static Brancher* cast(ActorLink* al);
        /// Static cast for a non-null pointer (to give a hint to optimizer)
        static const Brancher* cast(const ActorLink* al);

    protected:
        /// Constructor for creation
        Brancher(Home home);
        /// Constructor for cloning \a b
        Brancher(Space& home, Brancher& b);

    public:
        /// \name Brancher
        //@{
        /**
         * \brief Check status of brancher, return true if alternatives left
         *
         * This method is called when Space::status is called, it determines
         * whether to continue branching with this brancher or move on to
         * the (possibly) next brancher.
         *
         */
        virtual bool status(const Space& home) const = 0;
        /**
         * \brief Return choice
         *
         * Note that this method relies on the fact that it is called
         * immediately after a previous call to status. Moreover, the
         * member function can only be called once.
         */
        virtual const Choice* choice(Space& home) = 0;
        /// Return choice from \a e
        virtual const Choice* choice(const Space& home, Archive& e) = 0;
        /**
         * \brief Commit for choice \a c and alternative \a a
         *
         * The current brancher in the space \a home performs a commit from
         * the information provided by the choice \a c and the alternative \a a.
         *
         * An override can convert \a c to its own choice class with
         * down_cast.
         */
        virtual ExecStatus commit(Space& home, const Choice& c, unsigned int a) = 0;
        /**
         * \brief Create no-good literal for choice \a c and alternative \a a
         *
         * The current brancher in the space \a home creates a no-good literal
         * from the information provided by the choice \a c and the alternative
         * \a a. The brancher has the following options:
         *  - it returns nullptr for all alternatives \a a. This means that the
         *    brancher does not support no-good literals (default).
         *  - it returns nullptr for the last alternative \a a. This means that
         *    this alternative is equivalent to the negation of the disjunction
         *    of all other alternatives.
         *
         */
        GECODE_KERNEL_EXPORT
        virtual NGL* ngl(Space& home, const Choice& c, unsigned int a) const;
        /**
         * \brief Print branch for choice \a c and alternative \a a
         *
         * Prints an explanation of the alternative \a a of choice \a c
         * on the stream \a o.
         *
         */
        GECODE_KERNEL_EXPORT
        virtual void print(const Space& home, const Choice& c, unsigned int a, std::ostream& o) const;
        /**
         * \brief Replace the state of each random selector by its split for \a a
         *
         * Randomized selectors draw from copies of their state, so a choice
         * leaves the state unchanged. commit() calls this for the committed
         * alternative, which makes the state at a node a function of the
         * posted state and the path, reproduced by cloning and recomputation.
         * Posting and Space::random_split() use it to derive independent
         * streams. The default does nothing.
         */
        GECODE_KERNEL_EXPORT
        virtual void random_split(unsigned int a);
        //@}
        /// \name Id and group support
        //@{
        /// Return brancher id
        unsigned int id() const;
        /// Return group brancher belongs to
        BrancherGroup group() const;
        /// Add brancher to group \a g
        void group(BrancherGroup g);
        //@}
    };

    /**
     * \brief Local (space-shared) object
     *
     * Local objects must inherit from this base class.
     *
     */
    class LocalObject : public Actor {
        friend class ActorLink;
        friend class Space;
        friend class LocalHandle;

    protected:
        /// Constructor for creation
        LocalObject(Home home);
        /// Copy constructor
        LocalObject(Space& home, LocalObject& l);
        /// Static cast for a non-null pointer (to give a hint to optimizer)
        static LocalObject* cast(ActorLink* al);
        /// Static cast for a non-null pointer (to give a hint to optimizer)
        static const LocalObject* cast(const ActorLink* al);

    private:
        /// Make copy and set forwarding pointer
        GECODE_KERNEL_EXPORT void copy_and_forward(Space& home);

    public:
        /// Return forwarding pointer
        LocalObject* fwd(Space& home);
    };

    /**
     * \brief Handles for local (space-shared) objects
     *
     */
    class LocalHandle {
    private:
        /// The local object
        LocalObject* o;

    protected:
        /// Create local handle pointing to nullptr object
        LocalHandle();
        /// Create local handle that points to local object \a lo
        LocalHandle(LocalObject* lo);
        /// Copy constructor
        LocalHandle(const LocalHandle& lh) = default;

    public:
        /// Updating during cloning
        void update(Space& home, LocalHandle& lh);

    protected:
        /// Access to the local object
        LocalObject* object() const;
        /// Modify local object
        void object(LocalObject* n);
    };

    /**
     * \brief No-goods recorded from restarts
     *
     */
    class GECODE_VTABLE_EXPORT NoGoods {
    protected:
        /// Number of no-goods
        std::atomic<unsigned long int> n;

    public:
        /// Initialize
        NoGoods();
        /// Copy constructor
        NoGoods(const NoGoods& ng);
        /// Assignment operator
        NoGoods& operator=(const NoGoods& ng);
        /// Post no-goods
        GECODE_KERNEL_EXPORT
        virtual void post(Space& home) const;
        /// Return number of no-goods posted
        unsigned long int ng() const;
        /// %Set number of no-goods posted to \a n
        void ng(unsigned long int n);
        /// Destructor
        virtual ~NoGoods();
        /// Empty no-goods
        GECODE_KERNEL_EXPORT
        static NoGoods eng;
    };

    namespace Search {
        class Statistics;
        class Options;
        class MetaContextAccess;
    } // namespace Search

    /**
     * \defgroup TaskModelScriptMeta Meta search hooks
     *
     * A meta search engine keeps a \e hub space and searches clones of it
     * (\e spokes) with an inner engine: RBS runs spokes sequentially in
     * \e episodes; PBS runs one spoke per asset.
     *
     * Engines call Space::hub() on the hub with a HubContext (answered via
     * MetaDecision) and Space::spoke() on each spoke with a SpokeContext
     * (answered via SpokeCoverage).
     *
     * \ingroup TaskModelScript
     */
    //@{

    /// Meta search engine that calls a hook
    enum class MetaEngine : unsigned char {
        Restart,   ///< Restart-based search (RBS)
        Portfolio, ///< Portfolio-based search (PBS)
    };

    /**
     * \brief Event triggering a meta search hook
     *
     * In Space::hub(), the event that ended the episode (or \c Start before
     * the first). In Space::spoke(), the event that ended the previous episode
     * (or \c Start for the first episode and for portfolio assets).
     */
    enum class MetaEvent : unsigned char {
        Start,    ///< Search starts; no episode has run yet
        Solution, ///< Episode found a solution
        /// Episode exhausted a SpokeCoverage::Partial spoke (Full/Reduced end the engine directly)
        Exhausted,
        Incomplete, ///< Inner engine ended without a proof (e.g. LDS)
        Limit,      ///< Episode reached the cutoff
    };

    /**
     * \brief Action a meta search engine takes after Space::hub() returns
     *
     * The engine sets a default before calling hub(). Legality by event:
     *
     * | Event         | Restart   | Continue | Finish    |
     * |---------------|-----------|----------|-----------|
     * | \c Start      | default   | illegal  | legal     |
     * | \c Solution   | default   | legal    | legal     |
     * | \c Limit      | default   | legal    | legal     |
     * | \c Exhausted  | default   | illegal  | legal     |
     * | \c Incomplete | see below | illegal  | see below |
     *
     * After \c Incomplete, the default is \c Finish for SpokeCoverage::Full or
     * SpokeCoverage::Reduced, and \c Restart for SpokeCoverage::Partial.
     * Setting an illegal decision throws IllegalMetaDecision. PBS calls hub()
     * only with MetaEvent::Start.
     */
    enum class MetaDecision : unsigned char {
        /// Search a new spoke (at \c Start: start search)
        Restart,
        /**
         * Continue the current spoke: after \c Solution, search for the next
         * solution; after \c Limit, resume with the next cutoff as a fresh
         * budget. Constraints posted in hub() affect only later spokes (though
         * best-solution search still constrains the current spoke with each
         * solution); select \c Restart if the current spoke must respect new
         * hub constraints.
         */
        Continue,
        /// End the engine: next() returns nullptr with EndReason::Incomplete
        Finish,
    };

    /**
     * \brief Fraction of the hub's search space covered by a spoke
     *
     * Declared in Space::spoke(). Determines whether exhausting the spoke
     * proves that the hub has no further solutions and whether spoke no-goods
     * hold in the hub. Overstating coverage yields undefined results.
     */
    enum class SpokeCoverage : unsigned char {
        /// Adds only branching and implied constraints: exhaustion is a proof, no-goods hold in the hub
        Full,
        /**
         * Prunes solutions while preserving at least one (or an optimal one)
         * if any exists, e.g. symmetry breaking or dominance: exhaustion is a
         * proof, but no-goods do not hold in the hub and all-solutions search
         * misses pruned solutions.
         */
        Reduced,
        /// Explores a subset of the hub (e.g. LNS): exhaustion is no proof and no-goods do not hold
        Partial,
    };

    /**
     * \brief Information that a meta search engine passes to a hook
     *
     * Meta search engines create the contexts with
     * Search::MetaContextAccess, models only read them. All references and
     * pointers are valid only while the hook runs.
     */
    class MetaContext {
    protected:
        /// The engine calling the hook
        MetaEngine _engine;
        /// Why the hook is called
        MetaEvent _event;
        /// The episode
        unsigned long int _episode;
        /// The asset
        unsigned int _asset;
        /// The number of assets
        unsigned int _assets;
        /// The most recent solution (possibly nullptr)
        const Space* _last;
        /// The statistics of the finished episode
        const Search::Statistics& _statistics;
        /// The no-goods of the finished episode
        const NoGoods& _nogoods;
        /// Initialize, the arguments correspond to the access functions
        MetaContext(MetaEngine engine, MetaEvent event, unsigned long int episode, unsigned int asset,
                    unsigned int assets, const Space* last, const Search::Statistics& statistics,
                    const NoGoods& nogoods);

    public:
        /// Contexts are not copied
        MetaContext(const MetaContext&) = delete;
        /// Contexts are not assigned
        MetaContext& operator=(const MetaContext&) = delete;
        /// Return the engine calling the hook
        MetaEngine engine() const;
        /// Return why the hook is called
        MetaEvent event() const;
        /**
         * \brief Return the zero-based episode index (always 0 for PBS)
         *
         * Increments on each new RBS spoke: in hub(), the finished episode
         * (0 for \c Start); in spoke(), the starting episode.
         */
        unsigned long int episode() const;
        /// Return the asset of a portfolio, counting from zero (zero for RBS)
        unsigned int asset() const;
        /// Return the number of assets of a portfolio (one for RBS)
        unsigned int assets() const;
        /**
         * \brief Return the best solution known to the engine, or nullptr
         *
         * Either the engine's latest solution or a better one passed via
         * constrain(). Owned by the engine and valid only during the hook;
         * clone it to retain it.
         */
        const Space* last() const;
        /**
         * \brief Return the statistics of the finished episode
         *
         * Empty for \c Start. Use the statistics of the engine for totals.
         */
        const Search::Statistics& statistics() const;
        /**
         * \brief Return the no-goods of the finished episode
         *
         * Empty unless the spoke of that episode has SpokeCoverage::Full, so
         * they can always be posted in the hub.
         */
        const NoGoods& nogoods() const;
    };

    /// Context passed to Space::hub()
    class HubContext : public MetaContext {
        friend class Search::MetaContextAccess;

    protected:
        /// The decision
        MetaDecision _decision;
        /// Whether decision \a d is legal for event \a e (see MetaDecision)
        static bool legal(MetaEvent e, MetaDecision d);

    private:
        /// Initialize with the default decision \a d
        HubContext(MetaEngine engine, MetaEvent event, MetaDecision d, unsigned long int episode, unsigned int asset,
                   unsigned int assets, const Space* last, const Search::Statistics& statistics,
                   const NoGoods& nogoods);

    public:
        /// Return the decision
        MetaDecision decision() const;
        /**
         * \brief Set the decision to \a d, the last one set counts
         *
         * Throws IllegalMetaDecision if \a d is illegal for the event (see
         * MetaDecision).
         */
        void decision(MetaDecision d);
    };

    /// Context passed to Space::spoke()
    class SpokeContext : public MetaContext {
        friend class Search::MetaContextAccess;

    protected:
        /// The coverage
        SpokeCoverage _coverage;

    private:
        /// Initialize with coverage SpokeCoverage::Full
        SpokeContext(MetaEngine engine, MetaEvent event, unsigned long int episode, unsigned int asset,
                     unsigned int assets, const Space* last, const Search::Statistics& statistics,
                     const NoGoods& nogoods);

    public:
        /// Return the coverage
        SpokeCoverage coverage() const;
        /// Set the coverage to \a c, the last one set counts
        void coverage(SpokeCoverage c);
    };

    namespace Search {
        /**
         * \brief Creation of the contexts of meta search hooks
         *
         * For meta search engines, which create the contexts that they pass
         * to Space::hub() and Space::spoke(). The arguments correspond to the
         * access functions of MetaContext.
         */
        class MetaContextAccess {
        public:
            /// Return a context for Space::hub() with the default decision \a d
            static HubContext hub(MetaEngine engine, MetaEvent event, MetaDecision d, unsigned long int episode,
                                  unsigned int asset, unsigned int assets, const Space* last,
                                  const Statistics& statistics, const NoGoods& nogoods);
            /// Return a context for Space::spoke() with coverage SpokeCoverage::Full
            static SpokeContext spoke(MetaEngine engine, MetaEvent event, unsigned long int episode, unsigned int asset,
                                      unsigned int assets, const Space* last, const Statistics& statistics,
                                      const NoGoods& nogoods);
        };
    } // namespace Search

    //@}

    /**
     * \brief %Space status
     * \ingroup TaskSearch
     */
    enum class SpaceStatus {
        SS_FAILED, ///< %Space is failed
        SS_SOLVED, ///< %Space is solved (no brancher left)
        SS_BRANCH  ///< %Space must be branched (at least one brancher left)
    };
    using enum SpaceStatus;

    /**
     * \brief %Statistics for execution of status
     *
     */
    class StatusStatistics {
    public:
        /// Number of propagator executions
        unsigned long long int propagate;
        /// Initialize
        StatusStatistics();
        /// Reset information
        void reset();
        /// Return sum with \a s
        StatusStatistics operator+(const StatusStatistics& s);
        /// Increment by statistics \a s
        StatusStatistics& operator+=(const StatusStatistics& s);
    };

    /**
     * \brief %Statistics for execution of clone
     *
     */
    class CloneStatistics {
    public:
        /// Initialize
        CloneStatistics();
        /// Reset information
        void reset();
        /// Return sum with \a s
        CloneStatistics operator+(const CloneStatistics& s);
        /// Increment by statistics \a s
        CloneStatistics& operator+=(const CloneStatistics& s);
    };

    /**
     * \brief %Statistics for execution of commit
     *
     */
    class CommitStatistics {
    public:
        /// Initialize
        CommitStatistics();
        /// Reset information
        void reset();
        /// Return sum with \a s
        CommitStatistics operator+(const CommitStatistics& s);
        /// Increment by statistics \a s
        CommitStatistics& operator+=(const CommitStatistics& s);
    };

    /**
     * \brief Computation spaces
     */
    class GECODE_VTABLE_EXPORT Space : public HeapAllocated {
        friend class Home;
        friend class Actor;
        friend class Propagator;
        friend class PropagatorGroup;
        friend class Propagators;
        friend class Brancher;
        friend class BrancherGroup;
        friend class Branchers;
        friend class Advisor;
        template <class A>
        friend class Council;
        template <class VIC>
        friend class VarImp;
        template <class VarImp>
        friend class VarImpDisposer;
        friend class LocalObject;
        friend class Region;
        friend class AFC;
        friend class PostInfo;
        friend GECODE_KERNEL_EXPORT void trace(Home home, const TraceFilter& tf, int te, Tracer& t);

    private:
        /// Allocate tagged space-local propagator information
        GECODE_KERNEL_EXPORT void* local_info(unsigned int gid);
        /// Shared data for space
        Kernel::SharedSpaceData ssd;
        /// Performs memory management for space
        Kernel::MemoryManager mm;
#ifdef GECODE_HAS_CBS
        /// Global counter for variable ids
        unsigned int var_id_counter;
#endif
        /// Whether new propagator information is local to this space
        bool no_gpi;
        /// Doubly linked list of all propagators
        ActorLink pl;
        /// Doubly linked list of all branchers
        ActorLink bl;
        /**
         * \brief Points to the first brancher to be used for status
         *
         * If equal to &bl, no brancher does exist.
         */
        ActorLink* b_status;
        /**
         * \brief Points to the first brancher to be used for commit
         *
         * Note that \a b_commit can point to an earlier brancher
         * than \a b_status. This reflects the fact that the earlier
         * brancher is already done (that is, status on that brancher
         * returns false) but there might be still choices
         * referring to the earlier brancher.
         *
         * If equal to &bl, no brancher does exist.
         */
        ActorLink* b_commit;
        /// Find brancher with identity \a id
        Brancher* brancher(unsigned int id);

        /// Kill brancher \a b
        void kill(Brancher& b);
        /// Kill propagator \a p
        void kill(Propagator& p);

        /// Kill brancher with identity \a id
        GECODE_KERNEL_EXPORT
        void kill_brancher(unsigned int id);

        /// Reserved brancher id (never created)
        static const unsigned reserved_bid = 0U;

        /// Number of bits for status control
        static const unsigned int sc_bits = 2;
        /// No special features activated
        static const unsigned int sc_fast = 0;
        /// Disabled propagators are supported
        static const unsigned int sc_disabled = 1;
        /// Tracing is supported
        static const unsigned int sc_trace = 2;

        union {
            /// Data only available during propagation or branching
            struct {
                /**
                 * \brief Cost level with next propagator to be executed
                 *
                 * This maintains the following invariant (but only if the
                 * space does not perform propagation):
                 *  - If active points to a queue, this queue might contain
                 *    a propagator. However, there will be at least one queue
                 *    containing a propagator.
                 *  - Otherwise, active is smaller than the first queue
                 *    or larger than the last queue. Then, the space is stable.
                 *  - If active is larger than the last queue, the space is failed.
                 */
                ActorLink* active;
                /// Scheduled propagators according to cost
                ActorLink queue[std::to_underlying(PropCost::AC_MAX) + 1];
                /**
                 * \brief Id of next brancher to be created plus status control
                 *
                 * The last two bits are reserved for status control.
                 *
                 */
                unsigned int bid_sc;
                /// Number of subscriptions
                unsigned int n_sub;
                /// Propagator being executed, always recorded when non-failing
                Propagator* current;
                /// View trace information
                ViewTraceInfo vti;
                /// Current posting scope depth
                unsigned int post_depth;
                /// Whether an outer non-failing posting transaction is active
                bool post_non_failing;
                /// Whether the active posting transaction failed locally
                bool post_failed;
                /// Whether non-failing propagators or postings have been used
                bool non_failing_used;
            } p;
            /// Data available only during copying
            struct {
                /// Entries for updating variables
                VarImpBase* vars_u[AllVarConf::idx_c];
                /// Keep variables during copying without index structure
                VarImpBase* vars_noidx;
                /// Linked list of local objects
                LocalObject* local;
                /// Source space during clone construction
                Space* source;
            } c;
        } pc;
        /// Put propagator \a p into right queue
        void enqueue(Propagator* p);
        /// Run advisor \a a of \a p while non-failing propagators exist
        GECODE_KERNEL_EXPORT ExecStatus non_failing_advise(Propagator& p, Advisor& a, const Delta& d);
        /**
         * \brief Handle the failure of an advisor of \a p
         *
         * Fails the space unless \a p is running. Returns whether the failure is
         * local to a running non-failing \a p.
         */
        GECODE_KERNEL_EXPORT bool advisor_failed(Propagator& p);
        /**
         * \brief Test whether a direct failure stays local
         *
         * Inside a posting transaction the outermost post decides, otherwise
         * the running propagator.
         */
        GECODE_KERNEL_EXPORT bool non_failing_failure() const;
        /**
         * \name update, and dispose variables
         */
        //@{
#ifdef GECODE_HAS_VAR_DISPOSE
        /// Registered variable type disposers
        GECODE_KERNEL_EXPORT static VarImpDisposerBase* vd[AllVarConf::idx_d];
        /// Entries for disposing variables
        VarImpBase* _vars_d[AllVarConf::idx_d];
        /// Return reference to variables (dispose)
        template <class VIC>
        VarImpBase* vars_d() const;
        /// %Set reference to variables (dispose)
        template <class VIC>
        void vars_d(VarImpBase* x);
#endif
        /// Update all cloned variables
        void update(ActorLink** sub);
        //@}

        /// Recover variables without indexing structure
        void recover_noidx();

        /// Recover after failed clone construction
        void recover(Space& source);

        /// Test whether clone construction has not reached a disposable state
        bool is_partial_clone() const;

        /// First actor for forced disposal
        Actor** d_fst;
        /// Current actor for forced disposal
        Actor** d_cur;
        /// Last actor for forced disposal
        Actor** d_lst;

        /// Legacy unused status statistics
        GECODE_KERNEL_EXPORT static StatusStatistics unused_status;
        /// Legacy unused clone statistics
        GECODE_KERNEL_EXPORT static CloneStatistics unused_clone;
        /// Legacy unused commit statistics
        GECODE_KERNEL_EXPORT static CommitStatistics unused_commit;

        /**
         * \brief Clone space
         *
         * Assumes that the space is stable and not failed. If the space is
         * failed, an exception of type SpaceFailed is thrown. If the space
         * is not stable, an exception of SpaceNotStable is thrown.
         *
         * Otherwise, a clone of the space is returned.
         *
         * Throws an exception of type SpaceNotCloned when the copy constructor
         * of the Space class is not invoked during cloning.
         *
         */
        GECODE_KERNEL_EXPORT Space* _clone();

        /**
         * \brief Commit choice \a c for alternative \a a
         *
         * The current brancher in the space performs a commit from
         * the information provided by the choice \a c
         * and the alternative \a a. The statistics information \a stat is
         * updated.
         *
         * Note that no propagation is performed (to support path
         * recomputation), in order to perform propagation the member
         * function status must be used.
         *
         * Committing with choices must be carried
         * out in the same order as the choices have been
         * obtained by the member function Space::choice().
         *
         * It is perfectly okay to add constraints interleaved with
         * choices (provided they are in the right order).
         * However, if propagation is performed by calling the member
         * function status and then new choices are
         * computed, these choices are different.
         *
         * Only choices can be used that are up-to-date in the following
         * sense: if a new choice is created (via the choice member
         * function), no older choices can be used.
         *
         * Committing throws the following exceptions:
         *  - SpaceNoBrancher, if the space has no current brancher (it is
         *    already solved).
         *  - SpaceIllegalAlternative, if \a a is not smaller than the number
         *    of alternatives supported by the choice \a c.
         */
        GECODE_KERNEL_EXPORT
        void _commit(const Choice& c, unsigned int a);

        /**
         * \brief Commit choice \a c for alternative \a a if possible
         *
         * The current brancher in the space performs a commit from
         * the information provided by the choice \a c
         * and the alternative \a a. The statistics information \a stat is
         * updated.
         *
         * Note that no propagation is performed (to support path
         * recomputation), in order to perform propagation the member
         * function status must be used.
         *
         * Committing with choices must be carried
         * out in the same order as the choices have been
         * obtained by the member function Space::choice().
         *
         * It is perfectly okay to add constraints interleaved with
         * choices (provided they are in the right order).
         * However, if propagation is performed by calling the member
         * function status and then new choices are
         * computed, these choices are different.
         *
         * Only choices can be used that are up-to-date in the following
         * sense: if a new choice is created (via the choice member
         * function), no older choices can be used.
         *
         * Committing throws the following exceptions:
         *  - SpaceIllegalAlternative, if \a a is not smaller than the number
         *    of alternatives supported by the choice \a c.
         */
        GECODE_KERNEL_EXPORT
        void _try_commit(const Choice& c, unsigned int a);

        /// Find trace recorder if exists
        GECODE_KERNEL_EXPORT
        TraceRecorder* find_trace_recorder();
        /// Trace posting event
        GECODE_KERNEL_EXPORT
        void post(const PostInfo& pi);

        /**
         * \brief Notice that an actor must be disposed
         *
         * Note that \a a might be a marked pointer where the mark
         * indicates that \a a is a trace recorder.
         */
        GECODE_KERNEL_EXPORT
        void ap_notice_dispose(Actor* a, bool d);
        /**
         * \brief Ignore that an actor must be disposed
         *
         * Note that \a a might be a marked pointer where the mark
         * indicates that \a a is a trace recorder.
         */
        GECODE_KERNEL_EXPORT
        void ap_ignore_dispose(Actor* a, bool d);

    public:
        /**
         * \brief Suppress global propagator information during scoped posting
         * \ingroup TaskModelScript
         *
         * New propagators keep their information in the space, with normal
         * identifiers and groups but zero AFC. Group changes stay local to the
         * space. Clones copy this information and start with ordinary posting
         * enabled. Rewriting preserves the original propagator's information.
         *
         * UseGPI enables global information within this scope. Both contexts
         * restore the previous setting on destruction, including unwinding.
         * The space must outlive them; contexts for the same space must be
         * destroyed in reverse order.
         */
        class NoGPI {
        private:
            /// Space in which to suppress global information
            Space& home;
            /// Previous setting
            bool previous;

        public:
            NoGPI(const NoGPI&) = delete;
            NoGPI& operator=(const NoGPI&) = delete;
            /// Suppress global information for new propagators in \a home
            explicit NoGPI(Space& home);
            /// Restore the previous setting
            ~NoGPI();
        };

        /**
         * \brief Enable global propagator information during scoped posting
         * \ingroup TaskModelScript
         *
         * Overrides NoGPI for new postings and restores the previous setting
         * on destruction. The lifetime and nesting rules of NoGPI also apply.
         */
        class UseGPI {
        private:
            /// Space in which to enable global information
            Space& home;
            /// Previous setting
            bool previous;

        public:
            UseGPI(const UseGPI&) = delete;
            UseGPI& operator=(const UseGPI&) = delete;
            /// Enable global information for new propagators in \a home
            explicit UseGPI(Space& home);
            /// Restore the previous setting
            ~UseGPI();
        };

        /**
         * \brief Default constructor
         * \ingroup TaskModelScript
         */
        GECODE_KERNEL_EXPORT
        Space();
        /**
         * \brief Constructor for cloning
         *
         * Must copy and update all data structures (such as variables
         * and variable arrays) required by the subclass of Space.
         *
         * Should not be used directly, use Space::clone to create a clone
         * of a Space.
         *
         * \ingroup TaskModelScript
         */
        GECODE_KERNEL_EXPORT
        Space(Space& s);
        /// Spaces are not assignable: use cloning to copy a space
        Space& operator=(const Space& s) = delete;
        /**
         * \brief Destructor
         * \ingroup TaskModelScript
         */
        GECODE_KERNEL_EXPORT
        virtual ~Space();
        /**
         * \brief Copying member function
         *
         * Must create a new object of the same class as this space using the
         * constructor for cloning.
         *
         * Should not be used directly, use Space::clone to create a clone
         * of a Space.
         *
         * \ingroup TaskModelScript
         */
        virtual Space* copy() = 0;
        /**
         * \brief Constrain function for best solution search
         *
         * Must constrain this space to be better than the so far best
         * solution \a best.
         *
         * An override can convert \a best to its own class with down_cast.
         *
         * The default function does nothing.
         *
         * \ingroup TaskModelScript
         */
        GECODE_KERNEL_EXPORT virtual void constrain(const Space& best);
        /**
         * \brief Compare solutions for best-solution search
         *
         * Returns whether this solution is better than, equivalent to, worse
         * than, or incomparable with \a other without modifying either. Must
         * agree with constrain(): solutions admitted by constrain(b) are
         * better than b, and a better b admits no more solutions. An override
         * can convert \a other to its own class with down_cast. Throws
         * SpaceNoComparison by default, so any override of constrain() must
         * also override compare().
         *
         * compare() ranks independently of any improvement step that
         * constrain() requires (such as the float steps of
         * FloatMinimizeSpace). With a nonzero step, an exhausted search proves
         * only that no solution improves on the best by more than that step.
         *
         * \ingroup TaskModelScript
         */
        GECODE_KERNEL_EXPORT virtual SpaceComparison compare(const Space& other) const;
        /**
         * \brief Check whether a solved space is a solution
         *
         * Search engines call this before reporting a solved space. The check
         * may assign more variables but must leave the space stable. It
         * returns \c Stopped when \a options.stop stops it, and may add its
         * work to \a stat.
         *
         * The default function returns SolutionCheck::Accept.
         *
         * \ingroup TaskModelScript
         */
        GECODE_KERNEL_EXPORT virtual SolutionCheck check_solution(Search::Statistics& stat,
                                                                  const Search::Options& options);
        /**
         * \brief Hub hook for meta search engines
         *
         * RBS calls hub() on the hub at \c Start and after episodes ending
         * with a solution, cutoff, partial exhaustion, or incomplete search
         * (exhausting a \c Full or \c Reduced spoke ends RBS directly with
         * Search::EndReason::Exhausted). PBS calls hub() once at \c Start
         * before creating assets.
         *
         * May post constraints in the hub and choose the next action via
         * \a hc.decision() (see MetaDecision); new constraints reach spokes
         * only on MetaDecision::Restart. Failing the hub ends the engine with
         * Search::EndReason::Exhausted regardless of decision. In best-solution
         * search, RBS constrains the hub with each new solution before calling
         * hub().
         *
         * Default: posts \a hc.nogoods() for RBS; removes all branchers for
         * PBS so spoke() defines each asset's branching. RBS reserves brancher
         * ids used in spoke() so hub branchers do not collide with spoke
         * no-goods, except for branchers posted dynamically during search (if
         * present in a \c Full spoke, hub() must not post branchers).
         *
         * \ingroup TaskModelScript
         */
        GECODE_KERNEL_EXPORT
        virtual void hub(HubContext& hc);
        /**
         * \brief Spoke hook for meta search engines
         *
         * RBS calls spoke() on each newly cloned spoke before searching it
         * (with MetaEvent::Start on the first episode and the preceding
         * episode's event thereafter). PBS calls spoke() once per asset with
         * MetaEvent::Start and the asset index.
         *
         * May post constraints and branchers and set \a sc.coverage() (default
         * SpokeCoverage::Full; only \c Full spokes contribute no-goods to
         * hub()). PBS throws Search::SpokeNoBrancher if the hub had branchers
         * before hub() and a non-failed spoke has none after spoke(). Default
         * does nothing.
         *
         * \ingroup TaskModelScript
         */
        GECODE_KERNEL_EXPORT
        virtual void spoke(SpokeContext& sc);

        /*
         * Member functions for search engines
         *
         */

        /**
         * \brief Query space status
         *
         * Propagates the space until fixpoint or failure;
         * updates the statistics information \a stat; and:
         *  - if the space is failed, SpaceStatus::SS_FAILED is returned.
         *  - if the space is not failed but the space has no brancher left,
         *    SpaceStatus::SS_SOLVED is returned.
         *  - otherwise, SpaceStatus::SS_BRANCH is returned.
         * \ingroup TaskSearch
         */
        GECODE_KERNEL_EXPORT
        SpaceStatus status(StatusStatistics& stat);
        /// Query space status without collecting statistics
        SpaceStatus status();
        /**
         * \brief Reserve in this space the brancher ids that clone \a s uses
         *
         * A meta search engine calls this on its hub after spoke() has run
         * on the clone \a s. A brancher that hub() posts later then never
         * gets the id of a brancher that spoke() posted, so a no-good
         * recorded in the spoke cannot reach the wrong brancher of the hub.
         *
         * \ingroup TaskSearch
         */
        void reserve_brancher_ids(const Space& s);

        /**
         * \brief Create new choice for current brancher
         *
         * This member function can only be called after the member function
         * Space::status on the same space has been called and in between
         * no non-const member function has been called on this space.
         *
         * Moreover, the member function can only be called at most once
         * (otherwise, it might generate conflicting choices).
         *
         * Note that the above invariant only pertains to calls of member
         * functions of the same space. If the invariant is violated, the
         * system is likely to crash (hopefully it does). In particular, if
         * applied to a space with no current brancher, the system will
         * crash.
         *
         * After a new choice has been created, no older choices
         * can be used on the space.
         *
         * If the status() member function has returned that the space has
         * no more branchers (that is, the result was either SS_FAILED or
         * SS_SOLVED), a call to choice() will return nullptr and purge
         * all remaining branchers inside the space. This is interesting
         * for the case SS_SOLVED, where the call to choice can serve as
         * garbage collection.
         *
         * Throws an exception of type SpaceNotStable when applied to a not
         * yet stable space.
         *
         * \ingroup TaskSearch
         */
        GECODE_KERNEL_EXPORT
        const Choice* choice();

        /**
         * \brief Create new choice from \a e
         *
         * The archived representation \a e must have been created from
         * a Choice that is compatible with this space (i.e., created from
         * the same model).
         *
         * \ingroup TaskSearch
         */
        GECODE_KERNEL_EXPORT
        const Choice* choice(Archive& e) const;

        /**
         * \brief Clone space
         *
         * Assumes that the space is stable and not failed. If the space is
         * failed, an exception of type SpaceFailed is thrown. If the space
         * is not stable, an exception of SpaceNotStable is thrown.
         *
         * Otherwise, a clone of the space is returned. The clone has the same
         * dynamic type as this space (see copy()). The result has the static
         * type of the object clone() is called on: for a \c Model \c m,
         * \c m.clone() returns a \c Model*, and cloning through a \c Space*
         * returns a \c Space*. Convert the latter with down_cast when the
         * model type is known.
         *
         * Throws an exception of type SpaceNotCloned when the copy constructor
         * of the Space class is not invoked during cloning.
         *
         * \ingroup TaskSearch
         */
        template <class Self>
        Self* clone(this const Self& self);
        /// Clone space and update the statistics \a stat, see clone()
        template <class Self>
        Self* clone(this const Self& self, CloneStatistics& stat);

        /**
         * \brief Commit choice \a c for alternative \a a
         *
         * The current brancher in the space performs a commit from
         * the information provided by the choice \a c
         * and the alternative \a a. The statistics information \a stat is
         * updated.
         *
         * Note that no propagation is performed (to support path
         * recomputation), in order to perform propagation the member
         * function status must be used.
         *
         * Committing with choices must be carried
         * out in the same order as the choices have been
         * obtained by the member function Space::choice().
         *
         * It is perfectly okay to add constraints interleaved with
         * choices (provided they are in the right order).
         * However, if propagation is performed by calling the member
         * function status and then new choices are
         * computed, these choices are different.
         *
         * Only choices can be used that are up-to-date in the following
         * sense: if a new choice is created (via the choice member
         * function), no older choices can be used.
         *
         * Committing throws the following exceptions:
         *  - SpaceNoBrancher, if the space has no current brancher (it is
         *    already solved).
         *  - SpaceIllegalAlternative, if \a a is not smaller than the number
         *    of alternatives supported by the choice \a c.
         *
         * \ingroup TaskSearch
         */
        /// Commit choice \a c for alternative \a a without collecting statistics
        void commit(const Choice& c, unsigned int a);
        /// Commit choice \a c for alternative \a a
        void commit(const Choice& c, unsigned int a, CommitStatistics& stat);
        /**
         * \brief If possible, commit choice \a c for alternative \a a
         *
         * The current brancher in the space performs a commit from
         * the information provided by the choice \a c
         * and the alternative \a a. The statistics information \a stat is
         * updated.
         *
         * Note that no propagation is performed (to support path
         * recomputation), in order to perform propagation the member
         * function status must be used.
         *
         * Committing with choices must be carried
         * out in the same order as the choices have been
         * obtained by the member function Space::choice().
         *
         * It is perfectly okay to add constraints interleaved with
         * choices (provided they are in the right order).
         * However, if propagation is performed by calling the member
         * function status and then new choices are
         * computed, these choices are different.
         *
         * Only choices can be used that are up-to-date in the following
         * sense: if a new choice is created (via the choice member
         * function), no older choices can be used.
         *
         * Committing throws the following exceptions:
         *  - SpaceIllegalAlternative, if \a a is not smaller than the number
         *    of alternatives supported by the choice \a c.
         *
         * \ingroup TaskSearch
         */
        /// If possible, commit choice \a c for alternative \a a without collecting statistics
        void try_commit(const Choice& c, unsigned int a);
        /// If possible, commit choice \a c for alternative \a a
        void try_commit(const Choice& c, unsigned int a, CommitStatistics& stat);
        /**
         * \brief Create no-good literal for choice \a c and alternative \a a
         *
         * The current brancher in the space \a home creates a no-good literal
         * from the information provided by the choice \a c and the alternative
         * \a a. The brancher has the following options:
         *  - it returns nullptr for all alternatives \a a. This means that the
         *    brancher does not support no-good literals.
         *  - it returns nullptr for the last alternative \a a. This means that
         *    this alternative is equivalent to the negation of the disjunction
         *    of all other alternatives.
         *
         * It throws the following exceptions:
         *  - SpaceIllegalAlternative, if \a a is not smaller than the number
         *    of alternatives supported by the choice \a c.
         *
         * \ingroup TaskSearch
         */
        GECODE_KERNEL_EXPORT
        NGL* ngl(const Choice& c, unsigned int a);

        /**
         * \brief Print branch for choice \a c and alternative \a a
         *
         * Prints an explanation of the alternative \a a of choice \a c
         * on the stream \a o.
         *
         * Print throws the following exceptions:
         *  - SpaceNoBrancher, if the space has no current brancher (it is
         *    already solved).
         *  - SpaceIllegalAlternative, if \a a is not smaller than the number
         *    of alternatives supported by the choice \a c.
         *
         * \ingroup TaskSearch
         */
        GECODE_KERNEL_EXPORT
        void print(const Choice& c, unsigned int a, std::ostream& o) const;
        /**
         * \brief Split all branchers' random selectors for spoke \a c
         *
         * Called by meta search engines after Space::spoke() so spokes cloned
         * from one hub (and branchers posted in spoke()) draw independent
         * streams. Splits by an engine-specific separator and the 64-bit
         * episode (RBS) or asset (PBS), including index 0 so nested engines
         * remain distinct. Model-owned generators are not split here; use
         * RndGenerator::split(const MetaContext&).
         *
         * \ingroup TaskSearch
         */
        GECODE_KERNEL_EXPORT
        void random_split(const MetaContext& c);

        /**
         * \brief Notice actor property
         *
         * Make the space notice that the actor \a a has the property \a p.
         * Note that the same property can only be noticed once for an actor
         * unless \a duplicate is true.
         * \ingroup TaskActor
         */
        GECODE_KERNEL_EXPORT
        void notice(Actor& a, ActorProperty p, bool duplicate = false);
        /**
         * \brief Ignore actor property
         *
         * Make the space ignore that the actor \a a has the property \a p.
         * Note that a property must be ignored before an actor is disposed.
         * \ingroup TaskActor
         */
        GECODE_KERNEL_EXPORT
        void ignore(Actor& a, ActorProperty p, bool duplicate = false);

        /**
         * \brief %Propagator \a p is subsumed
         *
         * First disposes the propagator and then returns subsumption.
         *
         * \warning Has a side-effect on the propagator. Overwrites
         *          the modification event delta of a propagator.
         *          Use only directly with returning from propagation.
         * \ingroup TaskActorStatus
         */
        ExecStatus ES_SUBSUMED(Propagator& p);
        /**
         * \brief %Propagator \a p is subsumed
         *
         * The size of the propagator is \a s.
         *
         * Note that the propagator must be subsumed and also disposed. So
         * in general, there should be code such as
         * \code return ES_SUBSUMED_DISPOSE(home,*this,dispose(home)) \endcode.
         *
         * \warning Has a side-effect on the propagator. Overwrites
         *          the modification event delta of a propagator.
         *          Use only directly with returning from propagation.
         * \ingroup TaskActorStatus
         */
        ExecStatus ES_SUBSUMED_DISPOSED(Propagator& p, size_t s);
        /**
         * \brief Return the status for rewriting disposed propagator \a p
         *
         * A failed replacement for a non-failing propagator is subsumed when
         * the space has not otherwise failed. All other replacement failures
         * retain ordinary hard-failure semantics.
         *
         * \ingroup TaskActorStatus
         */
        ExecStatus ES_REWRITE(Propagator& p, size_t s, ExecStatus es);
        /**
         * \brief %Propagator \a p has computed partial fixpoint
         *
         * %Set modification event delta to \a med and schedule propagator
         * accordingly.
         *
         * \warning Has a side-effect on the propagator.
         *          Use only directly with returning from propagation.
         * \ingroup TaskActorStatus
         */
        ExecStatus ES_FIX_PARTIAL(Propagator& p, const ModEventDelta& med);
        /**
         * \brief %Propagator \a p has not computed partial fixpoint
         *
         * Combine current modification event delta with \a and schedule
         * propagator accordingly.
         *
         * \warning Has a side-effect on the propagator.
         *          Use only directly with returning from propagation.
         * \ingroup TaskActorStatus
         */
        ExecStatus ES_NOFIX_PARTIAL(Propagator& p, const ModEventDelta& med);

        /**
         * \brief %Advisor \a a must be disposed
         *
         * Disposes the advisor and returns that the propagator of \a a
         * need not be run.
         *
         * \warning Has a side-effect on the advisor. Use only directly when
         *          returning from advise.
         * \ingroup TaskActorStatus
         */
        template <class A>
        ExecStatus ES_FIX_DISPOSE(Council<A>& c, A& a);
        /**
         * \brief %Advisor \a a must be disposed and its propagator must be run
         *
         * Disposes the advisor and returns that the propagator of \a a
         * must be run.
         *
         * \warning Has a side-effect on the advisor. Use only directly when
         *          returning from advise.
         * \ingroup TaskActorStatus
         */
        template <class A>
        ExecStatus ES_NOFIX_DISPOSE(Council<A>& c, A& a);
        /**
         * \brief %Advisor \a a must be disposed and its propagator must be forcefully rescheduled
         *
         * Disposes the advisor and returns that the propagator of \a a
         * must be run and must be forcefully rescheduled (including
         * recomputation of cost).
         *
         * \warning Has a side-effect on the advisor. Use only directly when
         *          returning from advise.
         * \ingroup TaskActorStatus
         */
        template <class A>
        ExecStatus ES_NOFIX_DISPOSE_FORCE(Council<A>& c, A& a);

        /**
         * \brief Fail space
         *
         * This is useful for failing outside of actors. Never use inside
         * a propagate or commit member function. The system will crash!
         * \ingroup TaskActor
         */
        void fail();
        /**
         * \brief Check whether space is failed
         *
         * Note that this does not perform propagation. This is useful
         * for posting actors: only if a space is not yet failed, new
         * actors are allowed to be created.
         * \ingroup TaskActor
         */
        bool failed() const;
        /**
         * \brief Return if space is stable (at fixpoint or failed)
         * \ingroup TaskActor
         */
        bool stable() const;
        /**
         * \brief Test whether a failed tell must keep a non-empty, consistent domain
         *
         * True once this space, or a space it was cloned from, has posted
         * through non_failing(Home). Otherwise a failed tell fails the space,
         * so the domain it leaves is never observed.
         * \ingroup TaskActor
         */
        bool failed_tell_keeps_domain() const;

        /// \name Conversion from Space to Home
        //@{
        /// Return a home for this space with the information that \a p is being rewritten
        Home operator()(Propagator& p);
        /// Return a home for this space with propagator group information \a pg
        Home operator()(PropagatorGroup pg);
        /// Return a home for this space with brancher group information \a bg
        Home operator()(BrancherGroup bg);
        //@}

        /**
         * \defgroup FuncMemSpace Space-memory management
         * \ingroup FuncMem
         */
        //@{
        /**
         * \brief Allocate block of \a n objects of type \a T from space heap
         *
         * Note that this function implements C++ semantics: the default
         * constructor of \a T is run for all \a n objects.
         *
         * The number of objects \a n must be greater than zero.
         */
        template <class T>
        T* alloc(long unsigned int n);
        /**
         * \brief Allocate block of \a n objects of type \a T from space heap
         *
         * Note that this function implements C++ semantics: the default
         * constructor of \a T is run for all \a n objects.
         *
         * The number of objects \a n must be greater than zero.
         */
        template <class T>
        T* alloc(long int n);
        /**
         * \brief Allocate block of \a n objects of type \a T from space heap
         *
         * Note that this function implements C++ semantics: the default
         * constructor of \a T is run for all \a n objects.
         *
         * The number of objects \a n must be greater than zero.
         */
        template <class T>
        T* alloc(unsigned int n);
        /**
         * \brief Allocate block of \a n objects of type \a T from space heap
         *
         * Note that this function implements C++ semantics: the default
         * constructor of \a T is run for all \a n objects.
         *
         * The number of objects \a n must be greater than zero.
         */
        template <class T>
        T* alloc(int n);
        /**
         * \brief Delete \a n objects allocated from space heap starting at \a b
         *
         * Note that this function implements C++ semantics: the destructor
         * of \a T is run for all \a n objects.
         *
         * Note that the memory is not freed, it is just scheduled for later
         * reusal.
         */
        template <class T>
        void free(T* b, long unsigned int n);
        /**
         * \brief Delete \a n objects allocated from space heap starting at \a b
         *
         * Note that this function implements C++ semantics: the destructor
         * of \a T is run for all \a n objects.
         *
         * Note that the memory is not freed, it is just scheduled for later
         * reusal.
         */
        template <class T>
        void free(T* b, long int n);
        /**
         * \brief Delete \a n objects allocated from space heap starting at \a b
         *
         * Note that this function implements C++ semantics: the destructor
         * of \a T is run for all \a n objects.
         *
         * Note that the memory is not freed, it is just scheduled for later
         * reusal.
         */
        template <class T>
        void free(T* b, unsigned int n);
        /**
         * \brief Delete \a n objects allocated from space heap starting at \a b
         *
         * Note that this function implements C++ semantics: the destructor
         * of \a T is run for all \a n objects.
         *
         * Note that the memory is not freed, it is just scheduled for later
         * reusal.
         */
        template <class T>
        void free(T* b, int n);
        /**
         * \brief Reallocate block of \a n objects starting at \a b to \a m objects of type \a T from the space heap
         *
         * Note that this function implements C++ semantics: the copy constructor
         * of \a T is run for all \f$\min(n,m)\f$ objects, the default
         * constructor of \a T is run for all remaining
         * \f$\max(n,m)-\min(n,m)\f$ objects, and the destrucor of \a T is
         * run for all \a n objects in \a b.
         *
         * Returns the address of the new block.
         */
        template <class T>
        T* realloc(T* b, long unsigned int n, long unsigned int m);
        /**
         * \brief Reallocate block of \a n objects starting at \a b to \a m objects of type \a T from the space heap
         *
         * Note that this function implements C++ semantics: the copy constructor
         * of \a T is run for all \f$\min(n,m)\f$ objects, the default
         * constructor of \a T is run for all remaining
         * \f$\max(n,m)-\min(n,m)\f$ objects, and the destrucor of \a T is
         * run for all \a n objects in \a b.
         *
         * Returns the address of the new block.
         */
        template <class T>
        T* realloc(T* b, long int n, long int m);
        /**
         * \brief Reallocate block of \a n objects starting at \a b to \a m objects of type \a T from the space heap
         *
         * Note that this function implements C++ semantics: the copy constructor
         * of \a T is run for all \f$\min(n,m)\f$ objects, the default
         * constructor of \a T is run for all remaining
         * \f$\max(n,m)-\min(n,m)\f$ objects, and the destrucor of \a T is
         * run for all \a n objects in \a b.
         *
         * Returns the address of the new block.
         */
        template <class T>
        T* realloc(T* b, unsigned int n, unsigned int m);
        /**
         * \brief Reallocate block of \a n objects starting at \a b to \a m objects of type \a T from the space heap
         *
         * Note that this function implements C++ semantics: the copy constructor
         * of \a T is run for all \f$\min(n,m)\f$ objects, the default
         * constructor of \a T is run for all remaining
         * \f$\max(n,m)-\min(n,m)\f$ objects, and the destrucor of \a T is
         * run for all \a n objects in \a b.
         *
         * Returns the address of the new block.
         */
        template <class T>
        T* realloc(T* b, int n, int m);
        /**
         * \brief Reallocate block of \a n pointers starting at \a b to \a m objects of type \a T* from the space heap
         *
         * Returns the address of the new block.
         *
         * This is a specialization for performance.
         */
        template <class T>
        T** realloc(T** b, long unsigned int n, long unsigned int m);
        /**
         * \brief Reallocate block of \a n pointers starting at \a b to \a m objects of type \a T* from the space heap
         *
         * Returns the address of the new block.
         *
         * This is a specialization for performance.
         */
        template <class T>
        T** realloc(T** b, long int n, long int m);
        /**
         * \brief Reallocate block of \a n pointers starting at \a b to \a m objects of type \a T* from the space heap
         *
         * Returns the address of the new block.
         *
         * This is a specialization for performance.
         */
        template <class T>
        T** realloc(T** b, unsigned int n, unsigned int m);
        /**
         * \brief Reallocate block of \a n pointers starting at \a b to \a m objects of type \a T* from the space heap
         *
         * Returns the address of the new block.
         *
         * This is a specialization for performance.
         */
        template <class T>
        T** realloc(T** b, int n, int m);
        /**
         * \brief Allocate memory of size \a s on space heap
         *
         * The size \a s must be greater than zero.
         */
        void* ralloc(size_t s);
        /// Free memory previously allocated with alloc (might be reused later)
        void rfree(void* p, size_t s);
        /// Reallocate memory block starting at \a b from size \a n to size \a s
        void* rrealloc(void* b, size_t n, size_t m);
        /// Allocate from freelist-managed memory
        template <size_t>
        void* fl_alloc();
        /**
         * \brief Return freelist-managed memory to freelist
         *
         * The first list element to be retuned is \a f, the last is \a l.
         */
        template <size_t>
        void fl_dispose(FreeList* f, FreeList* l);
        //@}
        /// Construction routines
        //@{
        /**
         * \brief Constructs a single object of type \a T from space heap using the default constructor.
         */
        template <class T>
        T& construct();
        /**
         * \brief Constructs a single object of type \a T from space heap using a unary constructor.
         *
         * The parameter is passed as a const reference.
         */
        template <class T, typename A1>
        T& construct(A1 const& a1);
        /**
         * \brief Constructs a single object of type \a T from space heap using a binary constructor.
         *
         * The parameters are passed as const references.
         */
        template <class T, typename A1, typename A2>
        T& construct(A1 const& a1, A2 const& a2);
        /**
         * \brief Constructs a single object of type \a T from space heap using a ternary constructor.
         *
         * The parameters are passed as const references.
         */
        template <class T, typename A1, typename A2, typename A3>
        T& construct(A1 const& a1, A2 const& a2, A3 const& a3);
        /**
         * \brief Constructs a single object of type \a T from space heap using a quaternary constructor.
         *
         * The parameters are passed as const references.
         */
        template <class T, typename A1, typename A2, typename A3, typename A4>
        T& construct(A1 const& a1, A2 const& a2, A3 const& a3, A4 const& a4);
        /**
         * \brief Constructs a single object of type \a T from space heap using a quinary constructor.
         *
         * The parameters are passed as const references.
         */
        template <class T, typename A1, typename A2, typename A3, typename A4, typename A5>
        T& construct(A1 const& a1, A2 const& a2, A3 const& a3, A4 const& a4, A5 const& a5);
        //@}

        /// \name Low-level support for AFC
        //@{
        /// %Set AFC decay factor to \a d
        void afc_decay(double d);
        /// Return AFC decay factor
        double afc_decay() const;
        /// Unshare AFC information for all propagators
        GECODE_KERNEL_EXPORT void afc_unshare();
        //@}

    protected:
        /**
         * \brief Class to iterate over propagators of a space
         *
         * Note that the iterator cannot be used during cloning.
         */
        class Propagators {
        private:
            /// Current space
            Space& home;
            /// Current queue
            ActorLink* q;
            /// Current propagator
            ActorLink* c;
            /// End mark
            ActorLink* e;

        public:
            /// Initialize
            Propagators(Space& home);
            /// Test whether there are propagators left
            bool operator()() const;
            /// Move iterator to next propagator
            void operator++();
            /// Return propagator
            Propagator& propagator() const;
        };
        /**
         * \brief Class to iterate over scheduled propagators of a space
         *
         * Note that the iterator cannot be used during cloning.
         */
        class ScheduledPropagators {
        private:
            /// current space
            Space& home;
            /// current queue
            ActorLink* q;
            /// current propagator
            ActorLink* c;
            /// end mark
            ActorLink* e;

        public:
            /// Initialize
            ScheduledPropagators(Space& home);
            /// Test whether there are propagators left
            bool operator()() const;
            /// Move iterator to next propagator
            void operator++();
            /// Return propagator
            Propagator& propagator() const;
        };
        /**
         * \brief Class to iterate over idle propagators of a space
         *
         * Note that the iterator cannot be used during cloning.
         */
        class IdlePropagators {
        private:
            /// Current propagator
            ActorLink* c;
            /// End mark
            ActorLink* e;

        public:
            /// Initialize
            IdlePropagators(Space& home);
            /// Test whether there are propagators left
            bool operator()() const;
            /// Move iterator to next propagator
            void operator++();
            /// Return propagator
            Propagator& propagator() const;
        };
        /**
         * \brief Class to iterate over branchers of a space
         *
         * Note that the iterator cannot be used during cloning.
         */
        class Branchers {
        private:
            /// current brancher
            ActorLink* c;
            /// end mark
            ActorLink* e;

        public:
            /// Initialize
            Branchers(Space& home);
            /// Test whether there are branchers left
            bool operator()() const;
            /// Move iterator to next brancher
            void operator++();
            /// Return propagator
            Brancher& brancher() const;
        };
    };

    /// Class to iterate over propagators in a group
    class Propagators {
    private:
        /// Propagators
        Space::Propagators ps;
        /// Current group
        PropagatorGroup g;

    public:
        /// Initialize
        Propagators(const Space& home, PropagatorGroup g);
        /// Test whether there are propagators left
        bool operator()() const;
        /// Move iterator to next propagator
        void operator++();
        /// Return propagator
        const Propagator& propagator() const;
    };

    /// Class to iterate over branchers in a group
    class Branchers {
    private:
        /// Branchers
        Space::Branchers bs;
        /// Current group
        BrancherGroup g;

    public:
        /// Initialize
        Branchers(const Space& home, BrancherGroup g);
        /// Test whether there are branchers left
        bool operator()() const;
        /// Move iterator to next brancher
        void operator++();
        /// Return propagator
        const Brancher& brancher() const;
    };

    /*
     * Memory management
     *
     */

    // Space allocation: general space heaps and free lists
    forceinline void*
    Space::ralloc(size_t s) {
        return mm.alloc(ssd.data().sm, s);
    }
    forceinline void
    Space::rfree(void* p, size_t s) {
        mm.reuse(p, s);
    }
    forceinline void*
    Space::rrealloc(void* _b, size_t n, size_t m) {
        char* b = static_cast<char*>(_b);
        if (n < m) {
            char* p = static_cast<char*>(ralloc(m));
            if (n > 0) {
                memcpy(p, b, n);
                rfree(b, n);
            }
            return p;
        }
        rfree(b + m, n - m);
        return b;
    }

    template <size_t s>
    forceinline void*
    Space::fl_alloc() {
        return mm.template fl_alloc<s>(ssd.data().sm);
    }
    template <size_t s>
    forceinline void
    Space::fl_dispose(FreeList* f, FreeList* l) {
        mm.template fl_dispose<s>(f, l);
    }

    /*
     * Typed allocation routines
     *
     */
    template <class T>
    forceinline T*
    Space::alloc(long unsigned int n) {
        T* p = static_cast<T*>(ralloc(sizeof(T) * n));
        for (long unsigned int i = 0; i < n; i++)
            (void)new (p + i) T();
        return p;
    }
    template <class T>
    forceinline T*
    Space::alloc(long int n) {
        assert(n >= 0);
        return alloc<T>(static_cast<long unsigned int>(n));
    }
    template <class T>
    forceinline T*
    Space::alloc(unsigned int n) {
        return alloc<T>(static_cast<long unsigned int>(n));
    }
    template <class T>
    forceinline T*
    Space::alloc(int n) {
        assert(n >= 0);
        return alloc<T>(static_cast<long unsigned int>(n));
    }

    template <class T>
    forceinline void
    Space::free(T* b, long unsigned int n) {
        for (long unsigned int i = 0; i < n; i++)
            b[i].~T();
        rfree(b, n * sizeof(T));
    }
    template <class T>
    forceinline void
    Space::free(T* b, long int n) {
        assert(n >= 0);
        free<T>(b, static_cast<long unsigned int>(n));
    }
    template <class T>
    forceinline void
    Space::free(T* b, unsigned int n) {
        free<T>(b, static_cast<long unsigned int>(n));
    }
    template <class T>
    forceinline void
    Space::free(T* b, int n) {
        assert(n >= 0);
        free<T>(b, static_cast<long unsigned int>(n));
    }

    template <class T>
    forceinline T*
    Space::realloc(T* b, long unsigned int n, long unsigned int m) {
        if (n < m) {
            T* p = static_cast<T*>(ralloc(sizeof(T) * m));
            for (long unsigned int i = 0; i < n; i++)
                (void)new (p + i) T(b[i]);
            for (long unsigned int i = n; i < m; i++)
                (void)new (p + i) T();
            free<T>(b, n);
            return p;
        }
        free<T>(b + m, n - m);
        return b;
    }
    template <class T>
    forceinline T*
    Space::realloc(T* b, long int n, long int m) {
        assert((n >= 0) && (m >= 0));
        return realloc<T>(b, static_cast<long unsigned int>(n), static_cast<long unsigned int>(m));
    }
    template <class T>
    forceinline T*
    Space::realloc(T* b, unsigned int n, unsigned int m) {
        return realloc<T>(b, static_cast<long unsigned int>(n), static_cast<long unsigned int>(m));
    }
    template <class T>
    forceinline T*
    Space::realloc(T* b, int n, int m) {
        assert((n >= 0) && (m >= 0));
        return realloc<T>(b, static_cast<long unsigned int>(n), static_cast<long unsigned int>(m));
    }

#define GECODE_KERNEL_REALLOC(T)                                                                                       \
    template <>                                                                                                        \
    forceinline T* Space::realloc<T>(T * b, long unsigned int n, long unsigned int m) {                                \
        return static_cast<T*>(rrealloc(b, n * sizeof(T), m * sizeof(T)));                                             \
    }                                                                                                                  \
    template <>                                                                                                        \
    forceinline T* Space::realloc<T>(T * b, long int n, long int m) {                                                  \
        assert((n >= 0) && (m >= 0));                                                                                  \
        return realloc<T>(b, static_cast<long unsigned int>(n), static_cast<long unsigned int>(m));                    \
    }                                                                                                                  \
    template <>                                                                                                        \
    forceinline T* Space::realloc<T>(T * b, unsigned int n, unsigned int m) {                                          \
        return realloc<T>(b, static_cast<long unsigned int>(n), static_cast<long unsigned int>(m));                    \
    }                                                                                                                  \
    template <>                                                                                                        \
    forceinline T* Space::realloc<T>(T * b, int n, int m) {                                                            \
        assert((n >= 0) && (m >= 0));                                                                                  \
        return realloc<T>(b, static_cast<long unsigned int>(n), static_cast<long unsigned int>(m));                    \
    }

    GECODE_KERNEL_REALLOC(bool)
    GECODE_KERNEL_REALLOC(signed char)
    GECODE_KERNEL_REALLOC(unsigned char)
    GECODE_KERNEL_REALLOC(signed short int)
    GECODE_KERNEL_REALLOC(unsigned short int)
    GECODE_KERNEL_REALLOC(signed int)
    GECODE_KERNEL_REALLOC(unsigned int)
    GECODE_KERNEL_REALLOC(signed long int)
    GECODE_KERNEL_REALLOC(unsigned long int)
    GECODE_KERNEL_REALLOC(float)
    GECODE_KERNEL_REALLOC(double)

#undef GECODE_KERNEL_REALLOC

    template <class T>
    forceinline T**
    Space::realloc(T** b, long unsigned int n, long unsigned int m) {
        return static_cast<T**>(rrealloc(b, n * sizeof(T*), m * sizeof(T*)));
    }
    template <class T>
    forceinline T**
    Space::realloc(T** b, long int n, long int m) {
        assert((n >= 0) && (m >= 0));
        return realloc<T*>(b, static_cast<long unsigned int>(n), static_cast<long unsigned int>(m));
    }
    template <class T>
    forceinline T**
    Space::realloc(T** b, unsigned int n, unsigned int m) {
        return realloc<T*>(b, static_cast<long unsigned int>(n), static_cast<long unsigned int>(m));
    }
    template <class T>
    forceinline T**
    Space::realloc(T** b, int n, int m) {
        assert((n >= 0) && (m >= 0));
        return realloc<T*>(b, static_cast<long unsigned int>(n), static_cast<long unsigned int>(m));
    }

#ifdef GECODE_HAS_VAR_DISPOSE
    template <class VIC>
    forceinline VarImpBase*
    Space::vars_d() const {
        return _vars_d[VIC::idx_d];
    }
    template <class VIC>
    forceinline void
    Space::vars_d(VarImpBase* x) {
        _vars_d[VIC::idx_d] = x;
    }
#endif

    forceinline bool
    Space::is_partial_clone() const {
        return d_fst == &Actor::sentinel;
    }

    // Space allocated entities: Actors, variable implementations, and advisors
    forceinline void
    Actor::operator delete(void*) {}
    forceinline void
    Actor::operator delete(void*, Space&) {}
    forceinline void*
    Actor::operator new(size_t s, Space& home) {
        return home.ralloc(s);
    }

    template <class VIC>
    forceinline void
    VarImp<VIC>::operator delete(void*) {}
    template <class VIC>
    forceinline void
    VarImp<VIC>::operator delete(void*, Space&) {}
    template <class VIC>
    forceinline void*
    VarImp<VIC>::operator new(size_t s, Space& home) {
        return home.ralloc(s);
    }

#ifndef __GNUC__
    forceinline void
    Advisor::operator delete(void*) {}
#endif
    forceinline void
    Advisor::operator delete(void*, Space&) {}
    forceinline void*
    Advisor::operator new(size_t s, Space& home) {
        return home.ralloc(s);
    }

    forceinline void
    NGL::operator delete(void*) {}
    forceinline void
    NGL::operator delete(void*, Space&) {}
    forceinline void*
    NGL::operator new(size_t s, Space& home) {
        return home.ralloc(s);
    }

    /*
     * No-goods
     *
     */
    forceinline
    NoGoods::NoGoods()
        : n(0) {}
    forceinline
    NoGoods::NoGoods(const NoGoods& ng0)
        : n(ng0.ng()) {}
    forceinline NoGoods&
    NoGoods::operator=(const NoGoods& ng0) {
        ng(ng0.ng());
        return *this;
    }
    forceinline unsigned long int
    NoGoods::ng() const {
        return n.load(std::memory_order_acquire);
    }
    forceinline void
    NoGoods::ng(unsigned long int n0) {
        n.store(n0, std::memory_order_release);
    }
    forceinline NoGoods::~NoGoods() = default;

    /*
     * Contexts of meta search hooks
     */
    forceinline
    MetaContext::MetaContext(MetaEngine engine, MetaEvent event, unsigned long int episode, unsigned int asset,
                             unsigned int assets, const Space* last, const Search::Statistics& statistics,
                             const NoGoods& nogoods)
        : _engine(engine), _event(event), _episode(episode), _asset(asset), _assets(assets), _last(last),
          _statistics(statistics), _nogoods(nogoods) {}
    forceinline MetaEngine
    MetaContext::engine() const {
        return _engine;
    }
    forceinline MetaEvent
    MetaContext::event() const {
        return _event;
    }
    forceinline unsigned long int
    MetaContext::episode() const {
        return _episode;
    }
    forceinline unsigned int
    MetaContext::asset() const {
        return _asset;
    }
    forceinline unsigned int
    MetaContext::assets() const {
        return _assets;
    }
    forceinline const Space*
    MetaContext::last() const {
        return _last;
    }
    forceinline const Search::Statistics&
    MetaContext::statistics() const {
        return _statistics;
    }
    forceinline const NoGoods&
    MetaContext::nogoods() const {
        return _nogoods;
    }

    forceinline bool
    HubContext::legal(MetaEvent e, MetaDecision d) {
        // Only an episode that found a solution or reached the cutoff continues
        return (d != MetaDecision::Continue) || (e == MetaEvent::Solution) || (e == MetaEvent::Limit);
    }
    forceinline
    HubContext::HubContext(MetaEngine engine, MetaEvent event, MetaDecision d, unsigned long int episode,
                           unsigned int asset, unsigned int assets, const Space* last,
                           const Search::Statistics& statistics, const NoGoods& nogoods)
        : MetaContext(engine, event, episode, asset, assets, last, statistics, nogoods), _decision(d) {
        assert(legal(event, d));
    }
    forceinline MetaDecision
    HubContext::decision() const {
        return _decision;
    }
    forceinline void
    HubContext::decision(MetaDecision d) {
        if (!legal(_event, d))
            throw IllegalMetaDecision("HubContext::decision");
        _decision = d;
    }

    forceinline
    SpokeContext::SpokeContext(MetaEngine engine, MetaEvent event, unsigned long int episode, unsigned int asset,
                               unsigned int assets, const Space* last, const Search::Statistics& statistics,
                               const NoGoods& nogoods)
        : MetaContext(engine, event, episode, asset, assets, last, statistics, nogoods),
          _coverage(SpokeCoverage::Full) {}
    forceinline SpokeCoverage
    SpokeContext::coverage() const {
        return _coverage;
    }
    forceinline void
    SpokeContext::coverage(SpokeCoverage c) {
        _coverage = c;
    }

    forceinline HubContext
    Search::MetaContextAccess::hub(MetaEngine engine, MetaEvent event, MetaDecision d, unsigned long int episode,
                                   unsigned int asset, unsigned int assets, const Space* last,
                                   const Statistics& statistics, const NoGoods& nogoods) {
        return HubContext(engine, event, d, episode, asset, assets, last, statistics, nogoods);
    }
    forceinline SpokeContext
    Search::MetaContextAccess::spoke(MetaEngine engine, MetaEvent event, unsigned long int episode, unsigned int asset,
                                     unsigned int assets, const Space* last, const Statistics& statistics,
                                     const NoGoods& nogoods) {
        return SpokeContext(engine, event, episode, asset, assets, last, statistics, nogoods);
    }

    /*
     * ActorLink
     *
     */
    forceinline ActorLink*
    ActorLink::prev() const {
        return _prev;
    }

    forceinline ActorLink*
    ActorLink::next() const {
        return _next;
    }

    forceinline ActorLink**
    ActorLink::next_ref() {
        return &_next;
    }

    forceinline void
    ActorLink::prev(ActorLink* al) {
        _prev = al;
    }

    forceinline void
    ActorLink::next(ActorLink* al) {
        _next = al;
    }

    forceinline void
    ActorLink::unlink() {
        ActorLink* p = _prev;
        ActorLink* n = _next;
        p->_next = n;
        n->_prev = p;
    }

    forceinline void
    ActorLink::init() {
        _next = this;
        _prev = this;
    }

    forceinline void
    ActorLink::head(ActorLink* a) {
        // Inserts al at head of link-chain (that is, after this)
        ActorLink* n = _next;
        this->_next = a;
        a->_prev = this;
        a->_next = n;
        n->_prev = a;
    }

    forceinline void
    ActorLink::tail(ActorLink* a) {
        // Inserts al at tail of link-chain (that is, before this)
        ActorLink* p = _prev;
        a->_next = this;
        this->_prev = a;
        p->_next = a;
        a->_prev = p;
    }

    forceinline bool
    ActorLink::empty() const {
        return _next == this;
    }

    template <class T>
    forceinline ActorLink*
    ActorLink::cast(T* a) {
        // Turning al into a reference is for gcc, assume is for MSVC
        GECODE_NOT_NULL(a);
        ActorLink& t = *a;
        return (&t);
    }

    template <class T>
    forceinline const ActorLink*
    ActorLink::cast(const T* a) {
        // Turning al into a reference is for gcc, assume is for MSVC
        GECODE_NOT_NULL(a);
        const ActorLink& t = *a;
        return (&t);
    }

    /*
     * Actor
     *
     */
    forceinline Actor*
    Actor::cast(ActorLink* al) {
        // Turning al into a reference is for gcc, assume is for MSVC
        GECODE_NOT_NULL(al);
        ActorLink& t = *al;
        return static_cast<Actor*>(&t);
    }

    forceinline const Actor*
    Actor::cast(const ActorLink* al) {
        // Turning al into a reference is for gcc, assume is for MSVC
        GECODE_NOT_NULL(al);
        const ActorLink& t = *al;
        return static_cast<const Actor*>(&t);
    }

    forceinline void
    Home::notice(Actor& a, ActorProperty p, bool duplicate) {
        s.notice(a, p, duplicate);
    }

    forceinline SpaceStatus
    Space::status() {
        StatusStatistics stat;
        return status(stat);
    }

    forceinline void
    Space::reserve_brancher_ids(const Space& s) {
        unsigned int n = s.pc.p.bid_sc >> sc_bits;
        if (n > (pc.p.bid_sc >> sc_bits))
            pc.p.bid_sc = (n << sc_bits) | (pc.p.bid_sc & ((1U << sc_bits) - 1U));
    }

    template <class Self>
    forceinline Self*
    Space::clone(this const Self& self) {
        CloneStatistics stat;
        return self.Space::clone(stat);
    }

    template <class Self>
    forceinline Self*
    Space::clone(this const Self& self, CloneStatistics&) {
        // Clone is only const for search engines. During cloning, several data
        // structures are updated (e.g. forwarding pointers), so we have to
        // cast away the constness. Cloning preserves the dynamic type.
        auto& home = const_cast<Space&>(static_cast<const Space&>(self));
        return down_cast<Self*>(home._clone());
    }

    forceinline void
    Space::commit(const Choice& c, unsigned int a) {
        CommitStatistics stat;
        commit(c, a, stat);
    }

    forceinline void
    Space::commit(const Choice& c, unsigned int a, CommitStatistics&) {
        _commit(c, a);
    }

    forceinline void
    Space::try_commit(const Choice& c, unsigned int a) {
        CommitStatistics stat;
        try_commit(c, a, stat);
    }

    forceinline void
    Space::try_commit(const Choice& c, unsigned int a, CommitStatistics&) {
        _try_commit(c, a);
    }

    forceinline double
    Space::afc_decay() const {
        return ssd.data().gpi.decay();
    }

    forceinline void
    Space::afc_decay(double d) {
        ssd.data().gpi.decay(d);
    }

    forceinline size_t
    Actor::dispose(Space&) {
        return sizeof(*this);
    }

    /*
     * Home for posting actors
     *
     */
    forceinline
    Home::Home(Space& s0, Propagator* p0, PropagatorGroup pg0, BrancherGroup bg0)
        : s(s0), p(p0), pg(pg0), bg(bg0) {}
    forceinline Home::
    operator Space&() {
        return s;
    }
    forceinline Home
    Home::operator()(Propagator& p) {
        return Home(s, &p);
    }
    forceinline Home
    Home::operator()(PropagatorGroup pg) {
        pg.gid |= this->pg.gid & Kernel::GPI::Info::NON_FAILING;
        return Home(s, nullptr, pg, BrancherGroup::def);
    }
    forceinline Home
    Home::operator()(BrancherGroup bg) {
        PropagatorGroup pg(PropagatorGroup::def);
        pg.gid |= this->pg.gid & Kernel::GPI::Info::NON_FAILING;
        return Home(s, nullptr, pg, bg);
    }
    forceinline void
    Home::mark_non_failing() {
        pg.gid |= Kernel::GPI::Info::NON_FAILING;
    }
    forceinline bool
    Home::is_non_failing() const {
        return (pg.gid & Kernel::GPI::Info::NON_FAILING) != 0;
    }
    forceinline Home
    non_failing(Home home) {
        home.mark_non_failing();
        return home;
    }
    forceinline Home
    Space::operator()(Propagator& p) {
        return Home(*this, &p);
    }
    forceinline Home
    Space::operator()(PropagatorGroup pg) {
        return Home(*this, nullptr, pg, BrancherGroup::def);
    }
    forceinline Home
    Space::operator()(BrancherGroup bg) {
        return Home(*this, nullptr, PropagatorGroup::def, bg);
    }
    forceinline Propagator*
    Home::propagator() const {
        return p;
    }
    forceinline PropagatorGroup
    Home::propagator_group() const {
        // The mark stays private, so that reusing the group cannot make a later post non-failing
        PropagatorGroup g(pg);
        g.gid &= Kernel::GPI::Info::GROUP_MASK;
        return g;
    }
    forceinline unsigned int
    Home::propagator_gid() const {
        return pg.gid;
    }
    forceinline BrancherGroup
    Home::brancher_group() const {
        return bg;
    }

    /*
     * View trace information
     *
     */
    forceinline void
    ViewTraceInfo::propagator(Propagator& p) {
        who = reinterpret_cast<Support::uptrint_t>(&p) | std::to_underlying(PROPAGATOR);
    }
    forceinline void
    ViewTraceInfo::brancher(Brancher& b) {
        who = reinterpret_cast<Support::uptrint_t>(&b) | std::to_underlying(BRANCHER);
    }
    forceinline void
    ViewTraceInfo::post(PropagatorGroup g) {
        who = (static_cast<Support::uptrint_t>(g.id()) << 2) | std::to_underlying(POST);
    }
    forceinline void
    ViewTraceInfo::other() {
        who = std::to_underlying(OTHER);
    }
    forceinline ViewTraceInfo::What
    ViewTraceInfo::what() const {
        return static_cast<What>(who & 0b11);
    }
    forceinline const Propagator&
    ViewTraceInfo::propagator() const {
        assert(what() == PROPAGATOR);
        // Because PROPAGATOR == 0
        return *reinterpret_cast<Propagator*>(who);
    }
    forceinline const Brancher&
    ViewTraceInfo::brancher() const {
        assert(what() == BRANCHER);
        return *reinterpret_cast<Brancher*>(who & ~static_cast<Support::uptrint_t>(0b11));
    }
    forceinline PropagatorGroup
    ViewTraceInfo::post() const {
        assert(what() == POST);
        return PropagatorGroup(static_cast<unsigned int>(who >> 2));
    }

    /*
     * Post information
     */
    forceinline
    PostInfo::PostInfo(Home home)
        : h(home), pg(home.propagator_group()), pid(h.ssd.data().gpi.pid()), vti(h.pc.p.vti),
          nested(h.pc.p.post_depth != 0) {
        if (!nested) {
            h.pc.p.post_non_failing = home.is_non_failing();
            if (h.pc.p.post_non_failing)
                h.pc.p.non_failing_used = true;
            h.pc.p.post_failed = false;
        }
        h.pc.p.post_depth++;
        h.pc.p.vti.post(pg);
    }

    forceinline PostInfo::~PostInfo() {
        if (!nested && (h.pc.p.post_non_failing || (h.pc.p.bid_sc & Space::sc_trace)))
            h.post(*this);
        h.pc.p.vti = vti;
        h.pc.p.post_depth--;
    }

    /*
     * Propagate trace information
     *
     */
    forceinline
    PropagateTraceInfo::PropagateTraceInfo(unsigned int i0, PropagatorGroup g0, const Propagator* p0, Status s0)
        : i(i0), g(g0), p(p0), s(s0) {}
    forceinline unsigned int
    PropagateTraceInfo::id() const {
        return i;
    }
    forceinline PropagatorGroup
    PropagateTraceInfo::group() const {
        return g;
    }
    forceinline const Propagator*
    PropagateTraceInfo::propagator() const {
        return p;
    }
    forceinline PropagateTraceInfo::Status
    PropagateTraceInfo::status() const {
        return s;
    }

    /*
     * Commit trace information
     *
     */
    forceinline
    CommitTraceInfo::CommitTraceInfo(const Brancher& b0, const Choice& c0, unsigned int a0)
        : b(b0), c(c0), a(a0) {}
    forceinline unsigned int
    CommitTraceInfo::id() const {
        return b.id();
    }
    forceinline BrancherGroup
    CommitTraceInfo::group() const {
        return b.group();
    }
    forceinline const Brancher&
    CommitTraceInfo::brancher() const {
        return b;
    }
    forceinline const Choice&
    CommitTraceInfo::choice() const {
        return c;
    }
    forceinline unsigned int
    CommitTraceInfo::alternative() const {
        return a;
    }

    /*
     * Post trace information
     *
     */
    forceinline
    PostTraceInfo::PostTraceInfo(PropagatorGroup g0, Status s0, unsigned int n0)
        : g(g0), s(s0), n(n0) {}
    forceinline PropagatorGroup
    PostTraceInfo::group() const {
        return g;
    }
    forceinline PostTraceInfo::Status
    PostTraceInfo::status() const {
        return s;
    }
    forceinline unsigned int
    PostTraceInfo::propagators() const {
        return n;
    }

    forceinline
    Space::NoGPI::NoGPI(Space& h)
        : home(h), previous(h.no_gpi) {
        home.no_gpi = true;
    }

    forceinline Space::NoGPI::~NoGPI() {
        home.no_gpi = previous;
    }

    forceinline
    Space::UseGPI::UseGPI(Space& h)
        : home(h), previous(h.no_gpi) {
        home.no_gpi = false;
    }

    forceinline Space::UseGPI::~UseGPI() {
        home.no_gpi = previous;
    }

    /*
     * Propagator
     *
     */
    forceinline Propagator*
    Propagator::cast(ActorLink* al) {
        // Turning al into a reference is for gcc, assume is for MSVC
        GECODE_NOT_NULL(al);
        ActorLink& t = *al;
        return static_cast<Propagator*>(&t);
    }

    forceinline const Propagator*
    Propagator::cast(const ActorLink* al) {
        // Turning al into a reference is for gcc, assume is for MSVC
        GECODE_NOT_NULL(al);
        const ActorLink& t = *al;
        return static_cast<const Propagator*>(&t);
    }

    forceinline Propagator*
    Propagator::fwd() const {
        return static_cast<Propagator*>(prev());
    }

    forceinline bool
    Propagator::local_info() const {
        return (reinterpret_cast<Support::uptrint_t>(gpi_disabled) & 0b10) != 0;
    }

    forceinline bool
    Propagator::disabled() const {
        return Support::marked(gpi_disabled);
    }

    forceinline void
    Propagator::disable(Space& home) {
        home.pc.p.bid_sc |= Space::sc_disabled;
        gpi_disabled = Support::fmark(gpi_disabled);
    }

    forceinline void
    Propagator::enable(Space& home) {
        (void)home;
        gpi_disabled = Support::clear_pointer_tag_bits(gpi_disabled);
    }

    forceinline Kernel::GPI::Info&
    Propagator::gpi() {
        return *static_cast<Kernel::GPI::Info*>(Support::clear_pointer_tag_bits<2>(gpi_disabled));
    }

    forceinline unsigned int
    Propagator::post_gid(Home home) {
        Space& s = home;
        unsigned int gid = home.propagator_gid();
        if ((s.pc.p.post_depth == 0) && (s.pc.p.current != nullptr) && s.pc.p.current->gpi().non_failing())
            gid |= Kernel::GPI::Info::NON_FAILING;
        return gid;
    }

    forceinline
    Propagator::Propagator(Home home)
        : gpi_disabled((home.propagator() != nullptr)
                           ?
                           // Inherit propagator information
                           home.propagator()->gpi_disabled
                           : static_cast<Space&>(home).no_gpi
                                 ? static_cast<Space&>(home).local_info(post_gid(home))
                                 :
                                 // New propagator information
                                 static_cast<Space&>(home).ssd.data().gpi.allocate(post_gid(home))) {
        u.advisors = nullptr;
        assert((u.med == 0) && (u.size == 0));
        static_cast<Space&>(home).pl.head(this);
        if (gpi().non_failing())
            static_cast<Space&>(home).pc.p.non_failing_used = true;
    }

    forceinline
    Propagator::Propagator(Space& home, Propagator& p)
        : gpi_disabled(p.gpi_disabled) {
        if (p.local_info()) {
            Kernel::GPI::Info* i = home.alloc<Kernel::GPI::Info>(1);
            *i = p.gpi();
            gpi_disabled = Support::join_pointer(i, p.disabled() ? 0b11 : 0b10);
        }
        u.advisors = nullptr;
        assert((u.med == 0) && (u.size == 0));
        // Set forwarding pointer
        p.prev(this);
    }

    forceinline ModEventDelta
    Propagator::modevent_delta() const {
        return u.med;
    }

    forceinline double
    Propagator::afc() const {
        return const_cast<Propagator&>(*this).gpi().afc;
    }

#ifdef GECODE_HAS_CBS
    forceinline void
    Propagator::solution_distribution(Space&, const SendMarginal&) const {}

    forceinline void
    Propagator::domain_size_sum(const InDecision&, unsigned int& size, unsigned int& size_b) const {
        size = 0;
        size_b = 0;
    }
#endif

    forceinline unsigned int
    Propagator::id() const {
        return const_cast<Propagator&>(*this).gpi().pid;
    }

    forceinline PropagatorGroup
    Propagator::group() const {
        return PropagatorGroup(const_cast<Propagator&>(*this).gpi().gid & Kernel::GPI::Info::GROUP_MASK);
    }

    forceinline void
    Propagator::group(PropagatorGroup g) {
        gpi().gid = (gpi().gid & Kernel::GPI::Info::NON_FAILING) | g.id();
    }

    forceinline ExecStatus
    Space::ES_SUBSUMED_DISPOSED(Propagator& p, size_t s) {
        p.u.size = s;
        return ES_SUBSUMED_;
    }

    forceinline ExecStatus
    Space::ES_REWRITE(Propagator& p, size_t s, ExecStatus es) {
        if ((es == ES_OK) || (p.gpi().non_failing() && !failed()))
            return ES_SUBSUMED_DISPOSED(p, s);
        return ES_FAILED;
    }

    forceinline ExecStatus
    Space::ES_SUBSUMED(Propagator& p) {
        p.u.size = p.dispose(*this);
        return ES_SUBSUMED_;
    }

    forceinline ExecStatus
    Space::ES_FIX_PARTIAL(Propagator& p, const ModEventDelta& med) {
        p.u.med = med;
        assert(p.u.med != 0);
        return ES_PARTIAL_;
    }

    forceinline ExecStatus
    Space::ES_NOFIX_PARTIAL(Propagator& p, const ModEventDelta& med) {
        p.u.med = AllVarConf::med_combine(p.u.med, med);
        assert(p.u.med != 0);
        return ES_PARTIAL_;
    }

    /*
     * Brancher
     *
     */
    forceinline Brancher*
    Brancher::cast(ActorLink* al) {
        // Turning al into a reference is for gcc, assume is for MSVC
        GECODE_NOT_NULL(al);
        ActorLink& t = *al;
        return static_cast<Brancher*>(&t);
    }

    forceinline const Brancher*
    Brancher::cast(const ActorLink* al) {
        // Turning al into a reference is for gcc, assume is for MSVC
        GECODE_NOT_NULL(al);
        const ActorLink& t = *al;
        return static_cast<const Brancher*>(&t);
    }

    forceinline
    Brancher::Brancher(Home _home)
        : gid(_home.brancher_group().gid) {
        Space& home = static_cast<Space&>(_home);
        bid = home.pc.p.bid_sc >> Space::sc_bits;
        home.pc.p.bid_sc += (1 << Space::sc_bits);
        if ((home.pc.p.bid_sc >> Space::sc_bits) == 0U)
            throw TooManyBranchers("Brancher::Brancher");
        // If no brancher available, make it the first one
        if (home.b_status == &home.bl) {
            home.b_status = this;
            if (home.b_commit == &home.bl)
                home.b_commit = this;
        }
        home.bl.tail(this);
    }

    forceinline
    Brancher::Brancher(Space&, Brancher& b)
        : bid(b.bid), gid(b.gid) {
        // Set forwarding pointer
        b.prev(this);
    }

    forceinline unsigned int
    Brancher::id() const {
        return bid;
    }

    forceinline BrancherGroup
    Brancher::group() const {
        return BrancherGroup(gid);
    }

    forceinline void
    Brancher::group(BrancherGroup g) {
        gid = g.id();
    }

    forceinline void
    Space::kill(Brancher& b) {
        assert(!failed());
        // Make sure that neither b_status nor b_commit does not point to b!
        if (b_commit == &b)
            b_commit = b.next();
        if (b_status == &b)
            b_status = b.next();
        b.unlink();
        rfree(&b, b.dispose(*this));
    }

    forceinline void
    Space::kill(Propagator& p) {
        assert(!failed());
        p.unlink();
        rfree(&p, p.dispose(*this));
        // Is the space already stable?
        if (pc.p.active < &pc.p.queue[0])
            return;
        // Enforce that empty queues are ignored
        do {
            assert(pc.p.active >= &pc.p.queue[0]);
            // First propagator or link back to queue?
            if (pc.p.active != pc.p.active->next())
                return; // A propagator is left in the queue
        } while (--pc.p.active >= &pc.p.queue[0]);
        // The space is stable now
        assert(pc.p.active < &pc.p.queue[0]);
    }

    forceinline Brancher*
    Space::brancher(unsigned int id) {
        /*
         * Due to weakly monotonic propagators the following scenario might
         * occur: a brancher has been committed with all its available
         * choices. Then, propagation determines less information
         * than before and the brancher now will create new choices.
         * Later, during recomputation, all of these choices
         * can be used together, possibly interleaved with
         * choices for other branchers. That means all branchers
         * must be scanned to find the matching brancher for the choice.
         *
         * b_commit tries to optimize scanning as it is most likely that
         * recomputation does not generate new choices during recomputation
         * and hence b_commit is moved from newer to older branchers.
         */
        ActorLink* b_old = b_commit;
        // Try whether we are lucky
        while (b_commit != &bl)
            if (id != Brancher::cast(b_commit)->id())
                b_commit = b_commit->next();
            else
                return Brancher::cast(b_commit);
        if (b_commit == &bl) {
            // We did not find the brancher, start at the beginning
            b_commit = bl.next();
            while (b_commit != b_old)
                if (id != Brancher::cast(b_commit)->id())
                    b_commit = b_commit->next();
                else
                    return Brancher::cast(b_commit);
        }
        return nullptr;
    }

    /*
     * Local objects
     *
     */

    forceinline LocalObject*
    LocalObject::cast(ActorLink* al) {
        // Turning al into a reference is for gcc, assume is for MSVC
        GECODE_NOT_NULL(al);
        ActorLink& t = *al;
        return static_cast<LocalObject*>(&t);
    }

    forceinline const LocalObject*
    LocalObject::cast(const ActorLink* al) {
        // Turning al into a reference is for gcc, assume is for MSVC
        GECODE_NOT_NULL(al);
        const ActorLink& t = *al;
        return static_cast<const LocalObject*>(&t);
    }

    forceinline
    LocalObject::LocalObject(Home home) {
        (void)home;
        ActorLink::cast(this)->prev(nullptr);
    }

    forceinline
    LocalObject::LocalObject(Space&, LocalObject&) {
        ActorLink::cast(this)->prev(nullptr);
    }

    forceinline LocalObject*
    LocalObject::fwd(Space& home) {
        if (prev() == nullptr)
            copy_and_forward(home);
        return LocalObject::cast(prev());
    }

    forceinline
    LocalHandle::LocalHandle()
        : o(nullptr) {}
    forceinline
    LocalHandle::LocalHandle(LocalObject* lo)
        : o(lo) {}
    forceinline LocalObject*
    LocalHandle::object() const {
        return o;
    }
    forceinline void
    LocalHandle::object(LocalObject* n) {
        o = n;
    }
    forceinline void
    LocalHandle::update(Space& home, LocalHandle& lh) {
        object(lh.object()->fwd(home));
    }

    /*
     * Choices
     *
     */
    forceinline
    Choice::Choice(const Brancher& b, const unsigned int a)
        : bid(b.id()), alt(a) {}

    forceinline unsigned int
    Choice::alternatives() const {
        return alt;
    }

    forceinline unsigned int
    Choice::id() const {
        return bid;
    }

    forceinline Choice::~Choice() = default;

    /*
     * No-good literal
     *
     */
    forceinline bool
    NGL::leaf() const {
        return Support::marked(nl);
    }
    forceinline NGL*
    NGL::next() const {
        return static_cast<NGL*>(Support::clear_pointer_tag_bits(nl));
    }
    forceinline void
    NGL::leaf(bool l) {
        nl = l ? Support::fmark(nl) : Support::clear_pointer_tag_bits(nl);
    }
    forceinline void
    NGL::next(NGL* n) {
        nl = Support::marked(nl) ? Support::mark(n) : n;
    }
    forceinline NGL*
    NGL::add(NGL* n, bool l) {
        nl = Support::marked(nl) ? Support::mark(n) : n;
        n->leaf(l);
        return n;
    }

    forceinline
    NGL::NGL()
        : nl(nullptr) {}
    forceinline
    NGL::NGL(Space&)
        : nl(nullptr) {}
    forceinline
    NGL::NGL(Space&, NGL&)
        : nl(nullptr) {}
    forceinline size_t
    NGL::dispose(Space&) {
        return sizeof(*this);
    }

    /*
     * Advisor
     *
     */
    template <class A>
    forceinline
    Advisor::Advisor(Space&, Propagator& p, Council<A>& c) {
        // Store propagator and forwarding in prev()
        ActorLink::prev(&p);
        // Link to next advisor in next()
        ActorLink::next(c.advisors);
        c.advisors = static_cast<A*>(this);
    }

    forceinline
    Advisor::Advisor(Space&, Advisor&) {}

    forceinline bool
    Advisor::disposed() const {
        return prev() == nullptr;
    }

    forceinline Advisor*
    Advisor::cast(ActorLink* al) {
        return static_cast<Advisor*>(al);
    }

    forceinline const Advisor*
    Advisor::cast(const ActorLink* al) {
        return static_cast<const Advisor*>(al);
    }

    forceinline ActorLink*
    Advisor::link(Advisor& a) {
        return static_cast<ActorLink*>(&a);
    }

    forceinline Propagator&
    Advisor::propagator() const {
        assert(!disposed());
        return *Propagator::cast(ActorLink::prev());
    }

    template <class A>
    forceinline void
    Advisor::dispose(Space&, Council<A>&) {
        assert(!disposed());
        ActorLink::prev(nullptr);
        // Shorten chains of disposed advisors by one, if possible
        Advisor* n = Advisor::cast(next());
        if ((n != nullptr) && n->disposed())
            next(n->next());
    }

    forceinline const ViewTraceInfo&
    Advisor::operator()(const Space& home) const {
        return home.pc.p.vti;
    }

    template <class A>
    forceinline ExecStatus
    Space::ES_FIX_DISPOSE(Council<A>& c, A& a) {
        a.dispose(*this, c);
        return ES_FIX;
    }

    template <class A>
    forceinline ExecStatus
    Space::ES_NOFIX_DISPOSE(Council<A>& c, A& a) {
        a.dispose(*this, c);
        return ES_NOFIX;
    }

    template <class A>
    forceinline ExecStatus
    Space::ES_NOFIX_DISPOSE_FORCE(Council<A>& c, A& a) {
        a.dispose(*this, c);
        return ES_NOFIX_FORCE;
    }

    /*
     * Advisor council
     *
     */

    template <class A>
    forceinline
    Council<A>::Council(Space&)
        : advisors(nullptr) {}

    template <class A>
    forceinline bool
    Council<A>::empty() const {
        ActorLink* a = advisors;
        while ((a != nullptr) && static_cast<A*>(a)->disposed())
            a = a->next();
        advisors = a;
        return a == nullptr;
    }

    template <class A>
    forceinline void
    Council<A>::update(Space& home, Council<A>& c) {
        // Skip all disposed advisors
        {
            ActorLink* a = c.advisors;
            while ((a != nullptr) && static_cast<A*>(a)->disposed())
                a = a->next();
            c.advisors = a;
        }
        // Are there any advisors to be cloned?
        if (c.advisors != nullptr) {
            // The propagator in from-space
            Propagator* p_f = &static_cast<A*>(c.advisors)->propagator();
            // The propagator in to-space
            Propagator* p_t = Propagator::cast(p_f->prev());
            // Advisors in from-space
            ActorLink** a_f = &c.advisors;
            // Advisors in to-space
            A* a_t = nullptr;
            // Enter advisor link early so failed clone recovery can restore links.
            assert(p_f->u.advisors == nullptr);
            p_f->u.advisors = c.advisors;
            try {
                while (*a_f != nullptr) {
                    if (static_cast<A*>(*a_f)->disposed()) {
                        *a_f = (*a_f)->next();
                    } else {
                        // Run specific copying part
                        A* a = new (home) A(home, *static_cast<A*>(*a_f));
                        // Set propagator pointer
                        a->prev(p_t);
                        // Set forwarding pointer
                        (*a_f)->prev(a);
                        // Link
                        a->next(a_t);
                        a_t = a;
                        advisors = a_t;
                        a_f = (*a_f)->next_ref();
                    }
                }
            } catch (...) {
                dispose(home);
                advisors = nullptr;
                for (ActorLink* a = c.advisors; a != nullptr; a = a->next())
                    if (!static_cast<A*>(a)->disposed())
                        a->prev(p_f);
                p_f->u.advisors = nullptr;
                throw;
            }
            advisors = a_t;
        } else {
            advisors = nullptr;
        }
    }

    template <class A>
    forceinline void
    Council<A>::dispose(Space& home) {
        ActorLink* a = advisors;
        while (a != nullptr) {
            if (!static_cast<A*>(a)->disposed())
                static_cast<A*>(a)->dispose(home, *this);
            a = a->next();
        }
    }

    /*
     * Advisor iterator
     *
     */
    template <class A>
    forceinline
    Advisors<A>::Advisors(const Council<A>& c)
        : a(c.advisors) {
        while ((a != nullptr) && static_cast<A*>(a)->disposed())
            a = a->next();
    }

    template <class A>
    forceinline bool
    Advisors<A>::operator()() const {
        return a != nullptr;
    }

    template <class A>
    forceinline void
    Advisors<A>::operator++() {
        do {
            a = a->next();
        } while ((a != nullptr) && static_cast<A*>(a)->disposed());
    }

    template <class A>
    forceinline A&
    Advisors<A>::advisor() const {
        return *static_cast<A*>(a);
    }

    /*
     * Space
     *
     */
    forceinline void
    Space::enqueue(Propagator* p) {
        ActorLink::cast(p)->unlink();
        ActorLink* c = &pc.p.queue[std::to_underlying(p->cost(*this, p->u.med).ac)];
        if (pc.p.non_failing_used && p->gpi().non_failing())
            c = &pc.p.queue[1];
        c->tail(ActorLink::cast(p));
        pc.p.active = std::max(c, pc.p.active);
    }

    forceinline void
    Space::fail() {
        pc.p.active = &pc.p.queue[std::to_underlying(PropCost::AC_MAX)] + 1;
        /*
         * Now active points beyond the last queue. This is essential as
         * enqueuing a propagator in a failed space keeps the space
         * failed.
         */
    }
    forceinline void
    Home::fail() {
        if (s.pc.p.post_non_failing)
            s.pc.p.post_failed = true;
        else
            s.fail();
    }

    forceinline bool
    Space::failed() const {
        return pc.p.active > &pc.p.queue[std::to_underlying(PropCost::AC_MAX)];
    }
    forceinline bool
    Home::failed() const {
        return s.failed() || s.pc.p.post_failed;
    }

    forceinline bool
    Space::stable() const {
        return ((pc.p.active < &pc.p.queue[0]) ||
                (pc.p.active > &pc.p.queue[std::to_underlying(PropCost::AC_MAX)]));
    }
    forceinline bool
    Space::failed_tell_keeps_domain() const {
        return pc.p.non_failing_used;
    }

    forceinline void
    Space::notice(Actor& a, ActorProperty p, bool d) {
        if (p == AP_DISPOSE) {
            ap_notice_dispose(&a, d);
        }
        if (p == AP_VIEW_TRACE) {
            pc.p.bid_sc |= sc_trace;
        }
        if (p == AP_TRACE) {
            pc.p.bid_sc |= sc_trace;
        }
        // Currently unused
        if (p == AP_WEAKLY) {
            // Nothing to do
        }
    }

    forceinline void
    Space::ignore(Actor& a, ActorProperty p, bool d) {
        // Check whether array has already been discarded as space
        // deletion is already in progress
        if ((p == AP_DISPOSE) && (d_fst != nullptr))
            ap_ignore_dispose(&a, d);
        if (p == AP_VIEW_TRACE) {
            // Nothing to do
        }
        if (p == AP_TRACE) {
            // Nothing to do
        }
        // Currently unused
        if (p == AP_WEAKLY) {
            // Nothing to do
        }
    }

    /*
     * Variable implementation
     *
     */
    template <class VIC>
    forceinline ActorLink**
    VarImp<VIC>::actor(PropCond pc) {
        assert((pc >= 0) && (pc < pc_max + 2));
        return (pc == 0) ? b.base : b.base + u.idx[pc - 1];
    }

    template <class VIC>
    forceinline ActorLink**
    VarImp<VIC>::actor_non_zero(PropCond pc) {
        assert((pc > 0) && (pc < pc_max + 2));
        return b.base + u.idx[pc - 1];
    }

    template <class VIC>
    forceinline unsigned int&
    VarImp<VIC>::idx(PropCond pc) {
        assert((pc > 0) && (pc < pc_max + 2));
        return u.idx[pc - 1];
    }

    template <class VIC>
    forceinline unsigned int
    VarImp<VIC>::idx(PropCond pc) const {
        assert((pc > 0) && (pc < pc_max + 2));
        return u.idx[pc - 1];
    }

    template <class VIC>
    forceinline
    VarImp<VIC>::VarImp(Space& home)
#ifdef GECODE_HAS_CBS
        : var_id(++home.var_id_counter)
#endif
    {
#ifndef GECODE_HAS_CBS
        (void)home;
#endif
        b.base = nullptr;
        entries = 0;
        for (PropCond pc = 1; pc < pc_max + 2; pc++)
            idx(pc) = 0;
        free_and_bits = 0;
    }

    template <class VIC>
    forceinline
    VarImp<VIC>::VarImp()
#ifdef GECODE_HAS_CBS
        : var_id(0)
#endif
    {
        b.base = nullptr;
        entries = 0;
        for (PropCond pc = 1; pc < pc_max + 2; pc++)
            idx(pc) = 0;
        free_and_bits = 0;
    }

#ifdef GECODE_HAS_CBS
    template <class VIC>
    forceinline unsigned int
    VarImp<VIC>::id() const {
        return var_id;
    }
#endif

    template <class VIC>
    forceinline unsigned int
    VarImp<VIC>::degree() const {
        assert(!copied());
        return entries;
    }

    template <class VIC>
    forceinline double
    VarImp<VIC>::afc() const {
        double d = 0.0;
        // Count the afc of each propagator
        {
            ActorLink** a = const_cast<VarImp<VIC>*>(this)->actor(0);
            ActorLink** e = const_cast<VarImp<VIC>*>(this)->actor_non_zero(pc_max + 1);
            while (a < e) {
                d += Propagator::cast(*a)->afc();
                a++;
            }
        }
        // Count the afc of each advisor's propagator
        {
            ActorLink** a = const_cast<VarImp<VIC>*>(this)->actor_non_zero(pc_max + 1);
            ActorLink** e = const_cast<VarImp<VIC>*>(this)->b.base + entries;
            while (a < e) {
                d += Advisor::cast(static_cast<ActorLink*>(Support::clear_pointer_tag_bits(*a)))->propagator().afc();
                a++;
            }
        }
        return d;
    }

    template <class VIC>
    forceinline ModEvent
    VarImp<VIC>::modevent(const Delta& d) {
        return d.me;
    }

    template <class VIC>
    forceinline unsigned int
    VarImp<VIC>::bits() const {
        return free_and_bits;
    }

    template <class VIC>
    forceinline unsigned int&
    VarImp<VIC>::bits() {
        return free_and_bits;
    }

#ifdef GECODE_HAS_VAR_DISPOSE
    template <class VIC>
    forceinline VarImp<VIC>*
    VarImp<VIC>::vars_d(Space& home) {
        return static_cast<VarImp<VIC>*>(home.vars_d<VIC>());
    }

    template <class VIC>
    forceinline void
    VarImp<VIC>::vars_d(Space& home, VarImp<VIC>* x) {
        home.vars_d<VIC>(x);
    }
#endif

    template <class VIC>
    forceinline bool
    VarImp<VIC>::copied() const {
        return Support::marked(b.fwd);
    }

    template <class VIC>
    forceinline VarImp<VIC>*
    VarImp<VIC>::forward() const {
        assert(copied());
        return static_cast<VarImp<VIC>*>(Support::unmark(b.fwd));
    }

    template <class VIC>
    forceinline VarImp<VIC>*
    VarImp<VIC>::next() const {
        assert(copied());
        return u.next;
    }

    template <class VIC>
    forceinline
    VarImp<VIC>::VarImp(Space& home, VarImp<VIC>& x)
#ifdef GECODE_HAS_CBS
        : var_id(x.var_id)
#endif
    {
        VarImpBase** reg;
        free_and_bits = x.free_and_bits & ((1 << free_bits) - 1);
        if (x.b.base == nullptr) {
            // Variable implementation needs no index structure
            reg = &home.pc.c.vars_noidx;
            assert(x.degree() == 0);
        } else {
            reg = &home.pc.c.vars_u[idx_c];
        }
        // Save subscriptions in copy
        b.base = x.b.base;
        entries = x.entries;
        for (PropCond pc = 1; pc < pc_max + 2; pc++)
            idx(pc) = x.idx(pc);

        // Set forwarding pointer
        x.b.fwd = static_cast<VarImp<VIC>*>(Support::mark(this));
        // Register original
        x.u.next = static_cast<VarImp<VIC>*>(*reg);
        *reg = &x;
    }

    template <class VIC>
    forceinline ModEvent
    VarImp<VIC>::me(const ModEventDelta& med) {
        return static_cast<ModEvent>((med & VIC::med_mask) >> VIC::med_fst);
    }

    template <class VIC>
    forceinline ModEventDelta
    VarImp<VIC>::med(ModEvent me) {
        return static_cast<ModEventDelta>(me << VIC::med_fst);
    }

    template <class VIC>
    forceinline ModEvent
    VarImp<VIC>::me_combine(ModEvent me1, ModEvent me2) {
        return VIC::me_combine(me1, me2);
    }

    template <class VIC>
    forceinline void
    VarImp<VIC>::schedule(Space& home, Propagator& p, ModEvent me, bool force) {
        if (VIC::med_update(p.u.med, me) || force)
            home.enqueue(&p);
    }

    template <class VIC>
    forceinline void
    VarImp<VIC>::schedule(Space& home, PropCond pc1, PropCond pc2, ModEvent me) {
        if (b.base == nullptr)
            return;
        ActorLink** begin = actor(pc1);
        ActorLink** end = actor_non_zero(pc2 + 1);
        while (end > begin) {
            end--;
            schedule(home, *Propagator::cast(*end), me);
        }
    }

    template <class VIC>
    forceinline void
    VarImp<VIC>::resize(Space& home) {
        if (b.base == nullptr) {
            assert((free_and_bits >> free_bits) == 0);
            // Create fresh dependency array with four entries
            free_and_bits += 4 << free_bits;
            b.base = home.alloc<ActorLink*>(4);
            for (int i = 0; i < pc_max + 1; i++)
                u.idx[i] = 0;
        } else {
            // Resize dependency array
            unsigned int n = degree();
            // Find out whether the area is most likely in the special area
            // reserved for subscriptions. If yes, just resize mildly otherwise
            // more aggressively
            ActorLink** s = static_cast<ActorLink**>(home.mm.subscriptions());
            unsigned int m = ((s <= b.base) && (b.base < s + home.pc.p.n_sub)) ? (n + 4) : ((n + 1) * 3 >> 1);
            ActorLink** prop = home.alloc<ActorLink*>(m);
            free_and_bits += (m - n) << free_bits;
            // Copy entries
            Heap::copy<ActorLink*>(prop, b.base, n);
            home.free<ActorLink*>(b.base, n);
            b.base = prop;
        }
    }

    template <class VIC>
    forceinline void
    VarImp<VIC>::enter(Space& home, Propagator* p, PropCond pc) {
        assert(pc <= pc_max);
        // Count one new subscription
        home.pc.p.n_sub += 1;
        if ((free_and_bits >> free_bits) == 0)
            resize(home);
        free_and_bits -= 1 << free_bits;

        // Enter subscription
        b.base[entries] = *actor_non_zero(pc_max + 1);
        entries++;
        for (PropCond j = pc_max; j > pc; j--) {
            *actor_non_zero(j + 1) = *actor_non_zero(j);
            idx(j + 1)++;
        }
        *actor_non_zero(pc + 1) = *actor(pc);
        idx(pc + 1)++;
        *actor(pc) = ActorLink::cast(p);

#ifdef GECODE_AUDIT
        ActorLink** f = actor(pc);
        while (f < (pc == pc_max + 1 ? b.base + entries : actor_non_zero(pc + 1)))
            if (*f == p)
                goto found;
            else
                f++;
        GECODE_NEVER;
    found:;
#endif
    }

    template <class VIC>
    forceinline void
    VarImp<VIC>::enter(Space& home, ActorLink* a) {
        // Note that a might be a marked pointer
        // Count one new subscription
        home.pc.p.n_sub += 1;
        if ((free_and_bits >> free_bits) == 0)
            resize(home);
        free_and_bits -= 1 << free_bits;

        // Enter subscription
        b.base[entries++] = *actor_non_zero(pc_max + 1);
        *actor_non_zero(pc_max + 1) = a;
    }

    template <class VIC>
    forceinline void
    VarImp<VIC>::subscribe(Space& home, Propagator& p, PropCond pc, bool assigned, ModEvent me, bool schedule) {
        if (assigned) {
            // Do not subscribe, just schedule the propagator
            if (schedule)
                VarImp<VIC>::schedule(home, p, ME_GEN_ASSIGNED);
        } else {
            enter(home, &p, pc);
            // Schedule propagator
            if (schedule && (pc != PC_GEN_ASSIGNED))
                VarImp<VIC>::schedule(home, p, me);
        }
    }

    template <class VIC>
    forceinline void
    VarImp<VIC>::subscribe(Space& home, Advisor& a, bool assigned, bool fail) {
        if (!assigned) {
            ActorLink* ma = static_cast<ActorLink*>(Support::join_pointer(Advisor::link(a), fail ? 1 : 0));
            enter(home, ma);
        }
    }

    template <class VIC>
    forceinline void
    VarImp<VIC>::reschedule(Space& home, Propagator& p, PropCond pc, bool assigned, ModEvent me) {
        if (assigned)
            VarImp<VIC>::schedule(home, p, ME_GEN_ASSIGNED);
        else if (pc != PC_GEN_ASSIGNED)
            VarImp<VIC>::schedule(home, p, me);
    }

    template <class VIC>
    void
    VarImp<VIC>::remove(Space& home, Propagator* p, PropCond pc) {
        assert(pc <= pc_max);
        ActorLink* a = ActorLink::cast(p);
        // Find actor in dependency array
        ActorLink** f = actor(pc);
#ifdef GECODE_AUDIT
        while (f < actor_non_zero(pc + 1))
            if (*f == a)
                goto found;
            else
                f++;
        GECODE_NEVER;
    found:;
#else
        while (*f != a)
            f++;
#endif
        // Remove actor
        *f = *(actor_non_zero(pc + 1) - 1);
        for (PropCond j = pc + 1; j < pc_max + 1; j++) {
            *(actor_non_zero(j) - 1) = *(actor_non_zero(j + 1) - 1);
            idx(j)--;
        }
        *(actor_non_zero(pc_max + 1) - 1) = b.base[entries - 1];
        idx(pc_max + 1)--;
        entries--;
        free_and_bits += 1 << free_bits;
        home.pc.p.n_sub -= 1;
    }

    template <class VIC>
    forceinline void
    VarImp<VIC>::cancel(Space& home, Propagator& p, PropCond pc) {
        if ((b.base != nullptr) && !home.is_partial_clone())
            remove(home, &p, pc);
    }

    template <class VIC>
    void
    VarImp<VIC>::remove(Space& home, ActorLink* a) {
        // Note that a might be a marked pointer
        // Find actor in dependency array
        ActorLink** f = actor_non_zero(pc_max + 1);
#ifdef GECODE_AUDIT
        while (f < b.base + entries)
            if (*f == a)
                goto found;
            else
                f++;
        GECODE_NEVER;
    found:;
#else
        while (*f != a)
            f++;
#endif
        // Remove actor
        *f = b.base[--entries];
        free_and_bits += 1 << free_bits;
        home.pc.p.n_sub -= 1;
    }

    template <class VIC>
    forceinline void
    VarImp<VIC>::cancel(Space& home, Advisor& a, bool fail) {
        if ((b.base != nullptr) && !home.is_partial_clone()) {
            ActorLink* ma = static_cast<ActorLink*>(Support::join_pointer(Advisor::link(a), fail ? 1 : 0));
            remove(home, ma);
        }
    }

    template <class VIC>
    forceinline void
    VarImp<VIC>::cancel(Space& home) {
        unsigned int n_sub = degree();
        home.pc.p.n_sub -= n_sub;
        unsigned int n = (free_and_bits >> free_bits) + n_sub;
        home.free<ActorLink*>(b.base, n);
        // Must be nullptr such that cloning works
        b.base = nullptr;
        // Must be 0 such that degree works
        entries = 0;
        // Must be nullptr such that afc works
        for (PropCond pc = 1; pc < pc_max + 2; pc++)
            idx(pc) = 0;
        free_and_bits &= (1 << free_bits) - 1;
    }

    template <class VIC>
    forceinline bool
    VarImp<VIC>::advise(Space& home, ModEvent me, Delta& d) {
        /*
         * An advisor that is executed might remove itself due to subsumption.
         * As entries are removed from front to back, the advisors must
         * be iterated in forward direction.
         */
        ActorLink** la = actor_non_zero(pc_max + 1);
        ActorLink** le = b.base + entries;
        if (la == le)
            return true;
        if (home.pc.p.non_failing_used) [[unlikely]]
            return advise_non_failing(home, me, d);
        d.me = me;
        // An advisor that is run, might be removed during execution.
        // As removal is done from the back the advisors have to be executed
        // in inverse order.
        do {
            Advisor* a = Advisor::cast(static_cast<ActorLink*>(Support::clear_pointer_tag_bits(*la)));
            assert(!a->disposed());
            Propagator& p = a->propagator();
            switch (p.advise(home, *a, d)) {
            case ES_FIX:
                break;
            case ES_FAILED:
                // Without non-failing propagators the failure is never local
                (void)home.advisor_failed(p);
                return false;
            case ES_NOFIX:
                schedule(home, p, me);
                break;
            case ES_NOFIX_FORCE:
                schedule(home, p, me, true);
                break;
            case ES_SUBSUMED_:
            default:
                GECODE_NEVER;
            }
        } while (++la < le);
        return true;
    }

    template <class VIC>
    bool
    VarImp<VIC>::advise_non_failing(Space& home, ModEvent me, Delta& d) {
        ActorLink** la = actor_non_zero(pc_max + 1);
        ActorLink** le = b.base + entries;
        d.me = me;
        // Whether an advisor of a running non-failing propagator failed
        bool local = false;
        do {
            Advisor* a = Advisor::cast(static_cast<ActorLink*>(Support::clear_pointer_tag_bits(*la)));
            assert(!a->disposed());
            Propagator& p = a->propagator();
            switch (home.non_failing_advise(p, *a, d)) {
            case ES_FIX:
                break;
            case ES_FAILED:
                // The space continues, so the other advisors must see the update
                if (home.advisor_failed(p)) {
                    local = true;
                    break;
                }
                return false;
            case ES_NOFIX:
                schedule(home, p, me);
                break;
            case ES_NOFIX_FORCE:
                schedule(home, p, me, true);
                break;
            case ES_SUBSUMED_:
            default:
                GECODE_NEVER;
            }
        } while (++la < le);
        // The space continues, so an assigned variable drops its subscriptions as notify() would
        if (local && (me == ME_GEN_ASSIGNED))
            cancel(home);
        return !local;
    }

    template <class VIC>
    void
    VarImp<VIC>::_fail(Space& home) {
        /*
         * An advisor that is executed might remove itself due to subsumption.
         * As entries are removed from front to back, the advisors must
         * be iterated in forward direction.
         */
        ActorLink** la = actor_non_zero(pc_max + 1);
        ActorLink** le = b.base + entries;
        if (la == le)
            return;
        // A direct failure of a non-failing propagator is not reported
        if (home.non_failing_failure())
            return;
        // An advisor that is run, might be removed during execution.
        // As removal is done from the back the advisors have to be executed
        // in inverse order.
        do {
            if (Support::marked(*la)) {
                Advisor* a = Advisor::cast(static_cast<ActorLink*>(Support::unmark(*la)));
                assert(!a->disposed());
                Propagator& p = a->propagator();
                p.advise(home, *a);
            }
        } while (++la < le);
    }

    template <class VIC>
    ModEvent
    VarImp<VIC>::fail(Space& home) {
        _fail(home);
        return ME_GEN_FAILED;
    }

    // Clang incorrectly reports an error on the access to u.idx[1] for BoolVarImp,
    // even though the access is guarded by pc_max > 0 which implies that the size is sufficient.
#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Warray-bounds"
#endif

    template <class VIC>
    forceinline void
    VarImp<VIC>::update(VarImp<VIC>* x, ActorLink**& sub) {
        // this refers to the variable to be updated (clone)
        // x refers to the original
        // Recover from copy
        x->b.base = b.base;
        x->u.idx[0] = u.idx[0];
        if (pc_max > 0 && sizeof(ActorLink**) > sizeof(unsigned int))
            x->u.idx[1] = u.idx[1];

        unsigned int np = static_cast<unsigned int>(x->actor_non_zero(pc_max + 1) - x->actor(0));
        unsigned int na = static_cast<unsigned int>(x->b.base + x->entries - x->actor_non_zero(pc_max + 1));
        unsigned int n = na + np;
        assert(n == x->degree());

        ActorLink** f = x->b.base;
        ActorLink** t = sub;

        sub += n;
        b.base = t;
        // Process propagator subscriptions
        while (np >= 4) {
            ActorLink* p3 = f[3]->prev();
            ActorLink* p0 = f[0]->prev();
            ActorLink* p1 = f[1]->prev();
            ActorLink* p2 = f[2]->prev();
            t[0] = p0;
            t[1] = p1;
            t[2] = p2;
            t[3] = p3;
            np -= 4;
            t += 4;
            f += 4;
        }
        if (np >= 2) {
            ActorLink* p0 = f[0]->prev();
            ActorLink* p1 = f[1]->prev();
            t[0] = p0;
            t[1] = p1;
            np -= 2;
            t += 2;
            f += 2;
        }
        if (np > 0) {
            ActorLink* p0 = f[0]->prev();
            t[0] = p0;
            t += 1;
            f += 1;
        }
        // Process advisor subscriptions
        while (na >= 4) {
            ptrdiff_t m0, m1, m2, m3;
            ActorLink* p3 = static_cast<ActorLink*>(Support::split_pointer(f[3], m3))->prev();
            ActorLink* p0 = static_cast<ActorLink*>(Support::split_pointer(f[0], m0))->prev();
            ActorLink* p1 = static_cast<ActorLink*>(Support::split_pointer(f[1], m1))->prev();
            ActorLink* p2 = static_cast<ActorLink*>(Support::split_pointer(f[2], m2))->prev();
            t[0] = static_cast<ActorLink*>(Support::join_pointer(p0, m0));
            t[1] = static_cast<ActorLink*>(Support::join_pointer(p1, m1));
            t[2] = static_cast<ActorLink*>(Support::join_pointer(p2, m2));
            t[3] = static_cast<ActorLink*>(Support::join_pointer(p3, m3));
            na -= 4;
            t += 4;
            f += 4;
        }
        if (na >= 2) {
            ptrdiff_t m0, m1;
            ActorLink* p0 = static_cast<ActorLink*>(Support::split_pointer(f[0], m0))->prev();
            ActorLink* p1 = static_cast<ActorLink*>(Support::split_pointer(f[1], m1))->prev();
            t[0] = static_cast<ActorLink*>(Support::join_pointer(p0, m0));
            t[1] = static_cast<ActorLink*>(Support::join_pointer(p1, m1));
            na -= 2;
            t += 2;
            f += 2;
        }
        if (na > 0) {
            ptrdiff_t m0;
            ActorLink* p0 = static_cast<ActorLink*>(Support::split_pointer(f[0], m0))->prev();
            t[0] = static_cast<ActorLink*>(Support::join_pointer(p0, m0));
        }
    }
#ifdef __clang__
#pragma clang diagnostic pop
#endif

    template <class VIC>
    forceinline void
    VarImp<VIC>::update(Space& home, ActorLink**& sub) {
        VarImp<VIC>* x = static_cast<VarImp<VIC>*>(home.pc.c.vars_u[idx_c]);
        while (x != nullptr) {
            VarImp<VIC>* n = x->next();
            x->forward()->update(x, sub);
            x = n;
        }
    }

    template <class VIC>
    forceinline void
    VarImp<VIC>::recover(Space& home, ActorLink**&) {
        VarImp<VIC>* x = static_cast<VarImp<VIC>*>(home.pc.c.vars_u[idx_c]);
        while (x != nullptr) {
            if (x->copied()) {
                VarImp<VIC>* n = x->next();
                VarImp<VIC>* copy = x->forward();
                x->b.base = copy->b.base;
                x->u.idx[0] = copy->u.idx[0];
                if (pc_max > 0 && sizeof(ActorLink**) > sizeof(unsigned int))
                    x->u.idx[1] = copy->u.idx[1];
                x = n;
            } else {
                break;
            }
        }
    }

    /*
     * Variable disposer
     *
     */
    template <class VarImp>
    VarImpDisposer<VarImp>::VarImpDisposer() {
#ifdef GECODE_HAS_VAR_DISPOSE
        Space::vd[VarImp::idx_d] = this;
#endif
    }

    template <class VarImp>
    void
    VarImpDisposer<VarImp>::dispose(Space& home, VarImpBase* _x) {
        VarImp* x = static_cast<VarImp*>(_x);
        do {
            x->dispose(home);
            x = static_cast<VarImp*>(x->next_d());
        } while (x != nullptr);
    }

    /*
     * Statistics
     */

    forceinline void
    StatusStatistics::reset() {
        propagate = 0;
    }
    forceinline
    StatusStatistics::StatusStatistics() {
        reset();
    }
    forceinline StatusStatistics&
    StatusStatistics::operator+=(const StatusStatistics& s) {
        propagate += s.propagate;
        return *this;
    }
    forceinline StatusStatistics
    StatusStatistics::operator+(const StatusStatistics& s) {
        StatusStatistics t(s);
        return t += *this;
    }

    forceinline void
    CloneStatistics::reset() {}

    forceinline
    CloneStatistics::CloneStatistics() {
        reset();
    }
    forceinline CloneStatistics
    CloneStatistics::operator+(const CloneStatistics&) {
        CloneStatistics s;
        return s;
    }
    forceinline CloneStatistics&
    CloneStatistics::operator+=(const CloneStatistics&) {
        return *this;
    }

    forceinline void
    CommitStatistics::reset() {}

    forceinline
    CommitStatistics::CommitStatistics() {
        reset();
    }
    forceinline CommitStatistics
    CommitStatistics::operator+(const CommitStatistics&) {
        CommitStatistics s;
        return s;
    }
    forceinline CommitStatistics&
    CommitStatistics::operator+=(const CommitStatistics&) {
        return *this;
    }

    /*
     * Cost computation
     *
     */

    forceinline
    PropCost::PropCost(PropCost::ActualCost ac0)
        : ac(ac0) {}

    forceinline PropCost
    PropCost::cost(PropCost::Mod m, PropCost::ActualCost lo, PropCost::ActualCost hi, unsigned int n) {
        if (n < 2)
            return (m == LO) ? AC_UNARY_LO : AC_UNARY_HI;
        if (n == 2)
            return (m == LO) ? AC_BINARY_LO : AC_BINARY_HI;
        if (n == 3)
            return (m == LO) ? AC_TERNARY_LO : AC_TERNARY_HI;
        return (m == LO) ? lo : hi;
    }

    forceinline PropCost
    PropCost::record() {
        return AC_RECORD;
    }
    forceinline PropCost
    PropCost::crazy(PropCost::Mod m, unsigned int n) {
        return cost(m, AC_CRAZY_LO, AC_CRAZY_HI, n);
    }
    forceinline PropCost
    PropCost::crazy(PropCost::Mod m, int n) {
        assert(n >= 0);
        return crazy(m, static_cast<unsigned int>(n));
    }
    forceinline PropCost
    PropCost::cubic(PropCost::Mod m, unsigned int n) {
        return cost(m, AC_CUBIC_LO, AC_CUBIC_HI, n);
    }
    forceinline PropCost
    PropCost::cubic(PropCost::Mod m, int n) {
        assert(n >= 0);
        return cubic(m, static_cast<unsigned int>(n));
    }
    forceinline PropCost
    PropCost::quadratic(PropCost::Mod m, unsigned int n) {
        return cost(m, AC_QUADRATIC_LO, AC_QUADRATIC_HI, n);
    }
    forceinline PropCost
    PropCost::quadratic(PropCost::Mod m, int n) {
        assert(n >= 0);
        return quadratic(m, static_cast<unsigned int>(n));
    }
    forceinline PropCost
    PropCost::linear(PropCost::Mod m, unsigned int n) {
        return cost(m, AC_LINEAR_LO, AC_LINEAR_HI, n);
    }
    forceinline PropCost
    PropCost::linear(PropCost::Mod m, int n) {
        assert(n >= 0);
        return linear(m, static_cast<unsigned int>(n));
    }
    forceinline PropCost
    PropCost::ternary(PropCost::Mod m) {
        return (m == LO) ? AC_TERNARY_LO : AC_TERNARY_HI;
    }
    forceinline PropCost
    PropCost::binary(PropCost::Mod m) {
        return (m == LO) ? AC_BINARY_LO : AC_BINARY_HI;
    }
    forceinline PropCost
    PropCost::unary(PropCost::Mod m) {
        return (m == LO) ? AC_UNARY_LO : AC_UNARY_HI;
    }

    /*
     * Iterators for propagators and branchers of a space
     *
     */
    forceinline
    Space::Propagators::Propagators(Space& home0)
        : home(home0), q(home.pc.p.active) {
        while (q >= &home.pc.p.queue[0]) {
            if (q->next() != q) {
                c = q->next();
                e = q;
                q--;
                return;
            }
            q--;
        }
        q = nullptr;
        if (!home.pl.empty()) {
            c = home.pl.next();
            e = &home.pl;
        } else {
            c = e = nullptr;
        }
    }
    forceinline bool
    Space::Propagators::operator()() const {
        return c != nullptr;
    }
    forceinline void
    Space::Propagators::operator++() {
        c = c->next();
        if (c == e) {
            if (q == nullptr) {
                c = nullptr;
            } else {
                while (q >= &home.pc.p.queue[0]) {
                    if (q->next() != q) {
                        c = q->next();
                        e = q;
                        q--;
                        return;
                    }
                    q--;
                }
                q = nullptr;
                if (!home.pl.empty()) {
                    c = home.pl.next();
                    e = &home.pl;
                } else {
                    c = nullptr;
                }
            }
        }
    }
    forceinline Propagator&
    Space::Propagators::propagator() const {
        return *Propagator::cast(c);
    }

    forceinline
    Space::ScheduledPropagators::ScheduledPropagators(Space& home0)
        : home(home0), q(home.pc.p.active) {
        while (q >= &home.pc.p.queue[0]) {
            if (q->next() != q) {
                c = q->next();
                e = q;
                q--;
                return;
            }
            q--;
        }
        q = c = e = nullptr;
    }
    forceinline bool
    Space::ScheduledPropagators::operator()() const {
        return c != nullptr;
    }
    forceinline void
    Space::ScheduledPropagators::operator++() {
        c = c->next();
        if (c == e) {
            if (q == nullptr) {
                c = nullptr;
            } else {
                while (q >= &home.pc.p.queue[0]) {
                    if (q->next() != q) {
                        c = q->next();
                        e = q;
                        q--;
                        return;
                    }
                    q--;
                }
                q = c = e = nullptr;
            }
        }
    }
    forceinline Propagator&
    Space::ScheduledPropagators::propagator() const {
        return *Propagator::cast(c);
    }

    forceinline
    Space::IdlePropagators::IdlePropagators(Space& home) {
        c = home.pl.next();
        e = &home.pl;
    }
    forceinline bool
    Space::IdlePropagators::operator()() const {
        return c != e;
    }
    forceinline void
    Space::IdlePropagators::operator++() {
        c = c->next();
    }
    forceinline Propagator&
    Space::IdlePropagators::propagator() const {
        return *Propagator::cast(c);
    }

    forceinline
    Space::Branchers::Branchers(Space& home)
        : c(home.bl.next()), e(&home.bl) {}
    forceinline bool
    Space::Branchers::operator()() const {
        return c != e;
    }
    forceinline void
    Space::Branchers::operator++() {
        c = c->next();
    }
    forceinline Brancher&
    Space::Branchers::brancher() const {
        return *Brancher::cast(c);
    }

    /*
     * Groups of actors
     */
    forceinline
    Group::Group(unsigned int gid0)
        : gid(gid0) {}

    forceinline bool
    Group::in(Group actor) const {
        return ((gid & GROUPID_MAX) == GROUPID_ALL) || ((gid & GROUPID_MAX) == (actor.gid & GROUPID_MAX));
    }

    forceinline bool
    Group::in() const {
        unsigned int id = gid & GROUPID_MAX;
        return (id != GROUPID_ALL) && (id != GROUPID_DEF);
    }

    forceinline unsigned int
    Group::id() const {
        return gid & GROUPID_MAX;
    }

    forceinline
    PropagatorGroup::PropagatorGroup(unsigned int gid)
        : Group(gid) {}

    forceinline Home
    PropagatorGroup::operator()(Space& home) {
        return Home(home, nullptr, *this, BrancherGroup::def);
    }

    forceinline bool
    PropagatorGroup::operator==(PropagatorGroup g) const {
        return id() == g.id();
    }

    forceinline PropagatorGroup&
    PropagatorGroup::move(Space&, Propagator& p) {
        if (id() != GROUPID_ALL)
            p.group(*this);
        return *this;
    }

    forceinline
    BrancherGroup::BrancherGroup(unsigned int gid)
        : Group(gid) {}

    forceinline Home
    BrancherGroup::operator()(Space& home) {
        return Home(home, nullptr, PropagatorGroup::def, *this);
    }

    forceinline bool
    BrancherGroup::operator==(BrancherGroup g) const {
        return id() == g.id();
    }

    forceinline BrancherGroup&
    BrancherGroup::move(Space&, Brancher& p) {
        if (id() != GROUPID_ALL)
            p.group(*this);
        return *this;
    }

    /*
     * Iterators for propagators and branchers in a group
     *
     */
    forceinline
    Propagators::Propagators(const Space& home, PropagatorGroup g0)
        : ps(const_cast<Space&>(home)), g(g0) {
        while (ps() && !g.in(ps.propagator().group()))
            ++ps;
    }
    forceinline bool
    Propagators::operator()() const {
        return ps();
    }
    forceinline void
    Propagators::operator++() {
        do
            ++ps;
        while (ps() && !g.in(ps.propagator().group()));
    }
    forceinline const Propagator&
    Propagators::propagator() const {
        return ps.propagator();
    }

    forceinline
    Branchers::Branchers(const Space& home, BrancherGroup g0)
        : bs(const_cast<Space&>(home)), g(g0) {
        while (bs() && !g.in(bs.brancher().group()))
            ++bs;
    }
    forceinline bool
    Branchers::operator()() const {
        return bs();
    }
    forceinline void
    Branchers::operator++() {
        do
            ++bs;
        while (bs() && !g.in(bs.brancher().group()));
    }
    forceinline const Brancher&
    Branchers::brancher() const {
        return bs.brancher();
    }

    /*
     * Space construction support
     *
     */
    template <class T>
    forceinline T&
    Space::construct() {
        return alloc<T>(1);
    }
    template <class T, typename A1>
    forceinline T&
    Space::construct(A1 const& a1) {
        T& t = *static_cast<T*>(ralloc(sizeof(T)));
        new (&t) T(a1);
        return t;
    }
    template <class T, typename A1, typename A2>
    forceinline T&
    Space::construct(A1 const& a1, A2 const& a2) {
        T& t = *static_cast<T*>(ralloc(sizeof(T)));
        new (&t) T(a1, a2);
        return t;
    }
    template <class T, typename A1, typename A2, typename A3>
    forceinline T&
    Space::construct(A1 const& a1, A2 const& a2, A3 const& a3) {
        T& t = *static_cast<T*>(ralloc(sizeof(T)));
        new (&t) T(a1, a2, a3);
        return t;
    }
    template <class T, typename A1, typename A2, typename A3, typename A4>
    forceinline T&
    Space::construct(A1 const& a1, A2 const& a2, A3 const& a3, A4 const& a4) {
        T& t = *static_cast<T*>(ralloc(sizeof(T)));
        new (&t) T(a1, a2, a3, a4);
        return t;
    }
    template <class T, typename A1, typename A2, typename A3, typename A4, typename A5>
    forceinline T&
    Space::construct(A1 const& a1, A2 const& a2, A3 const& a3, A4 const& a4, A5 const& a5) {
        T& t = *static_cast<T*>(ralloc(sizeof(T)));
        new (&t) T(a1, a2, a3, a4, a5);
        return t;
    }

} // namespace Gecode

// STATISTICS: kernel-core
