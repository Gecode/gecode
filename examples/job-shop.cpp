/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2019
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

#include <gecode/model/driver.hh>

#include <algorithm>
#include <cassert>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace Gecode;

/*
 * This model mirrors the Gecode 6 job-shop example.  The search flow is
 * intentionally kept explicit because that example combines probing,
 * dichotomic adjustment, and a final restart-based branch-and-bound solve.
 *
 * It uses ideas from: D. Grimes and E. Hebrard, Solving Variants of the Job
 * Shop Scheduling Problem through Conflict-Directed Search, INFORMS Journal
 * of Computing, Volume 27, Issue 2, 2015.
 *
 * Warning: this solution is a sketch and not competitive as not all
 * techniques from the paper have been implemented.
 */

/// Default configuration settings
namespace JobShopConfig {
    /// Whether to print verbose information
    static const bool verbose = false;

    /// How many probes to perform
    static const unsigned int probes = 50U;
    /// How many failures maximal per probe
    static const unsigned int fail_probe = 10000U;

    /// How much time to spend on probing
    static const unsigned int time_probe = 30U * 1000U;
    /// How much time to spend on adjusting
    static const unsigned int time_adjust = 30U * 1000U;
    /// How much time to spend on solving
    static const unsigned int time_solve = 60U * 1000U;

    /// Restart scale factor
    static const double restart_scale = 5000.0;
    /// Restart base
    static const double restart_base = 1.3;
} // namespace JobShopConfig

namespace {

    /**
     * \brief Reader spec for job shop files
     *
     * Free text and \c # comments, then the numbers of jobs and machines,
     * then for each job a (machine, duration) pair per step, with 0-based
     * machines. This is the layout of the OR-Library and JSPLIB files. A file
     * may contain several instances, each optionally introduced by a line
     * <tt>instance NAME</tt>, as in OR-Library's \c jobshop1.txt. See
     * Instance::Spec for the spec language.
     *
     * \relates JobShop
     */
    const char* instance_spec = R"(format jobshop

comment "#" "+++"
instances {
  sections skip other {
    "instance {name:word}" optional
    "{n_jobs:1..} {n_machines:1..}" last {
      check n_jobs <= (gecode.int_max - 2) / 2 / n_machines "there are too many jobs and machines"

      repeat n_jobs as jobs {
        each job
        repeat n_machines as steps {
          each step
          machine: 0..<n_machines
          duration: 0..
        }
      }
    }
  }

  check distinct(job.machine) "a job uses a machine twice; each job must use every machine once"
  check sum(j in jobs: sum(j.duration)) <= gecode.int_max "the total duration is too large"
}
)";

    // Instances
    extern const int* js[];
    // Instance names
    extern const char* name[];

    /// A wrapper class for instance data
    class Spec {
    protected:
        /// Raw instance data
        const int* data;
        /// Instance data read from a file
        IntSharedArray file;
        /// Lower and upper bound
        int l, u;
        /// Name
        const char* n;

    public:
        /// Whether a valid specification has been found
        bool
        valid() const {
            return data != nullptr;
        }
        /// Return number of jobs
        int
        jobs() const {
            return data[0];
        }
        /// Return number of machines
        int
        machines() const {
            return data[1];
        }
        /// Return machine of step \a j in job \a i
        int
        machine(int i, int j) const {
            return data[2 + i * machines() * 2 + j * 2];
        }
        /// Return duration of step \a j in job \a i
        int
        duration(int i, int j) const {
            return data[2 + i * machines() * 2 + j * 2 + 1];
        }

    protected:
        /// Find instance by name \a s
        static const int*
        find(const char* s) {
            if (s == nullptr)
                return nullptr;
            for (int i = 0; ::name[i] != nullptr; i++)
                if (!strcmp(s, ::name[i]))
                    return js[i];
            return nullptr;
        }
        /// Compute lower bound
        int
        clower() const {
            int lb = 0;
            std::vector<int> mach(static_cast<std::size_t>(machines()));
            for (int i = 0; i < jobs(); i++) {
                int job = 0;
                for (int j = 0; j < machines(); j++) {
                    mach[machine(i, j)] += duration(i, j);
                    job += duration(i, j);
                }
                lb = std::max(lb, job);
            }
            for (int j = 0; j < machines(); j++)
                lb = std::max(lb, mach[j]);
            return lb;
        }
        /// Compute naive upper bound
        int
        cupper() const {
            int ub = 0;
            for (int i = 0; i < jobs(); i++)
                for (int j = 0; j < machines(); j++)
                    ub += duration(i, j);
            return ub;
        }

        /// Read instance file in \a opt, in the same layout as built-in data
        void
        read(const InstanceOptions& opt) {
            // The spec has checked the data
            Instance::Data d = opt.data();
            int j = static_cast<int>(d.integer("n_jobs")), m = static_cast<int>(d.integer("n_machines"));
            IntArgs mach = d.ints("machine"), dur = d.ints("duration");
            IntArgs a(2 + 2 * j * m);
            a[0] = j;
            a[1] = m;
            for (int i = 0; i < j * m; i++) {
                a[2 + 2 * i] = mach[i];
                a[2 + 2 * i + 1] = dur[i];
            }
            file = IntSharedArray(a);
            data = &file[0];
        }

    public:
        /**
         * \brief Initialize from the instance in \a opt
         *
         * The instance is a built-in instance name, or a file in the format
         * of \a opt. Throws Instance::Error if the file cannot be read.
         */
        Spec(const InstanceOptions& opt) : data(find(opt.instance())), l(0), u(0), n(opt.instance()) {
            if ((data == nullptr) && opt.is_file())
                read(opt);
            if (valid()) {
                l = clower();
                u = cupper();
            }
        }
        /// Return lower bound
        int
        lower() const {
            return l;
        }
        /// Return upper bound
        int
        upper() const {
            return u;
        }
        /// Return name
        const char*
        name() const {
            return n;
        }
    };

} // namespace

/**
 * \brief %Options for %JobShop problems
 *
 */
class JobShopOptions : public ModelDriverOptions<InstanceOptions> {
private:
    /// Whether to print schedule
    Driver::BoolOption _verbose;
    /// How many probes
    Driver::UnsignedIntOption _probes;
    /// How many failures per probe
    Driver::UnsignedIntOption _fail_probe;
    /// Time for probing
    Driver::UnsignedIntOption _time_probe;
    /// Time for adjusting
    Driver::UnsignedIntOption _time_adjust;
    /// Node limit per adjustment search
    Driver::UnsignedIntOption _node_adjust;
    /// Time for solving
    Driver::UnsignedIntOption _time_solve;
    /// Tie-breaking factor
    Driver::DoubleOption _tbf;

public:
    /// Initialize options for example with name \a s
    JobShopOptions(const char* s)
        : ModelDriverOptions<InstanceOptions>(s, instance_spec),
          _verbose("verbose", "whether to print schedule", JobShopConfig::verbose),
          _probes("probes", "how many probes to perform", JobShopConfig::probes),
          _fail_probe("fail-probe", "failure limit per probe", JobShopConfig::fail_probe),
          _time_probe("time-probe", "time-out for probing (in milliseconds)", JobShopConfig::time_probe),
          _time_adjust("time-adjust", "time-out for adjusting (in milliseconds)", JobShopConfig::time_adjust),
          _node_adjust("node-adjust", "node limit per adjustment search", 0U),
          _time_solve("time-solve", "time-out for solving (in milliseconds)", JobShopConfig::time_solve),
          _tbf("tbf", "tie-breaking factor", 0.0) {
        add(_verbose);
        add(_probes);
        add(_fail_probe);
        add(_time_probe);
        add(_time_adjust);
        add(_node_adjust);
        add(_time_solve);
        add(_tbf);
    }
    /// Return whether to print schedule
    bool
    verbose() const {
        return _verbose.value();
    }
    /// Return number of probes
    unsigned int
    probes() const {
        return _probes.value();
    }
    /// Return number of failures per probe
    unsigned int
    fail_probe() const {
        return _fail_probe.value();
    }
    /// Return time-out for probe
    unsigned int
    time_probe() const {
        return _time_probe.value();
    }
    /// Return time-out for adjust
    unsigned int
    time_adjust() const {
        return _time_adjust.value();
    }
    /// Return node limit per adjustment search
    unsigned int
    node_adjust() const {
        return _node_adjust.value();
    }
    /// Return time-out for solve
    unsigned int
    time_solve() const {
        return _time_solve.value();
    }
    /// Return tie-breaking factor
    double
    tbf() const {
        return _tbf.value();
    }
    /// Print help text for list of instances
    void
    help() override {
        ModelDriverOptions<InstanceOptions>::help();
        std::cerr << "\tAvailable instances:" << '\n' << "\t\t";
        for (int i = 1; ::name[i] != nullptr; i++) {
            std::cerr << ::name[i] << ", ";
            if (i % 4 == 0)
                std::cerr << '\n' << "\t\t";
        }
        std::cerr << '\n';
    }
};

namespace {

    enum { BRANCH_AFC, BRANCH_ACTION, BRANCH_CHB };
    enum { PROP_ORDER, PROP_UNARY };

    int
    step_index(int job, int step, int machines) {
        return job * machines + step;
    }

    struct Built {
        std::unique_ptr<ModelSpace> root;
        Model::IntRefArray start;
        IntRef makespan;
    };

    /// Return the tie-breaking limit for factor \a tbf, or none for no factor.
    BranchTbl
    tie_limit(double tbf) {
        if (tbf <= 0.0)
            return nullptr;
        return [tbf](const Space&, double w, double b) { return b - (b - w) * tbf; };
    }

    /**
     * Return the order merit that reads the declared integer object \a ints
     * over \a start and Boolean object \a bools over the orders.
     */
    template <class IntObject, class BoolObject>
    BoolBranchMerit
    declared_order_merit(ModelBranchObject<IntObject> ints, ModelBranchObject<BoolObject> bools,
                         const Model::IntRefArray& start, const std::vector<int>& fst, const std::vector<int>& snd) {
        return [ints, bools, start, fst, snd](const Space& home, BoolVar, int i) {
            const ModelSpace& space = down_cast<const ModelSpace&>(home);
            const IntObject& int_object = space.object(ints);
            IntVar a = space.var(start[fst[i]]);
            IntVar b = space.var(start[snd[i]]);
            return (space.object(bools)[i] + int_object[fst[i]] + int_object[snd[i]]) / (a.size() + b.size());
        };
    }

    /// Declare the objects of the order branching and return its merit.
    BoolBranchMerit
    order_merit(Model& model, const JobShopOptions& opt, const Model::IntRefArray& start,
                const Model::BoolExprArgs& sorder, const std::vector<int>& fst, const std::vector<int>& snd) {
        switch (opt.branching()) {
        case BRANCH_AFC:
            (void)afc(model, start, opt.decay());
            return [start, fst, snd](const Space& home, BoolVar x, int i) {
                const ModelSpace& space = down_cast<const ModelSpace&>(home);
                IntVar a = space.var(start[fst[i]]);
                IntVar b = space.var(start[snd[i]]);
                return (x.afc() + a.afc() + b.afc()) / (a.size() + b.size());
            };
        case BRANCH_ACTION: {
            const ModelIntAction ints = action(model, start, opt.decay());
            return declared_order_merit(ints, action(model, sorder, opt.decay()), start, fst, snd);
        }
        default: {
            const ModelIntCHB ints = chb(model, start);
            return declared_order_merit(ints, chb(model, sorder), start, fst, snd);
        }
        }
    }

    /**
     * \file
     * \brief %Example: Job Shop Scheduling
     *
     * The instance is either the name of a built-in instance (such as
     * \c ft06) or a file in the OR-Library and JSPLIB layout. In a file
     * with several instances, such as OR-Library's \c jobshop1.txt, select
     * one with \c -param \c instance=la01 (or by number). Use
     * \c -spec with a spec file for other layouts; like the example's
     * own spec, it must define \c n_jobs, \c n_machines, \c machine, and
     * \c duration, and check them in the same way.
     *
     * \ingroup Example
     */
    Model
    job_shop_model(const JobShopOptions& opt, bool solving, Model::IntRefArray& start, IntRef& makespan) {
        const Spec spec(opt);
        const int n = spec.jobs(), m = spec.machines();
        Model model;
        start = model.int_vars(n * m, 0, spec.upper());
        makespan = model.int_var(spec.lower(), spec.upper());
        // Keep task indices in job order, including for the branching merits.
        std::vector<int> by_machine(m * n);
        IntArgs duration(n * m);
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < m; j++) {
                const int task = step_index(i, j, m);
                by_machine[spec.machine(i, j) * n + i] = task;
                duration[task] = spec.duration(i, j);
                if (j > 0)
                    rel(model, start[task - 1] + duration[task - 1] <= start[task]);
            }
            const int last = step_index(i, m - 1, m);
            rel(model, start[last] + duration[last] <= makespan);
        }
        if (!solving || opt.propagation() == PROP_UNARY) {
            for (int j = 0; j < m; j++) {
                Model::IntExprArgs machine(n);
                IntArgs times(n);
                for (int i = 0; i < n; i++) {
                    const int task = by_machine[j * n + i];
                    machine[i] = start[task];
                    times[i] = duration[task];
                }
                unary(model, machine, times);
            }
        }
        if (solving) {
            auto orders = model.bool_auxs(m * n * (n - 1) / 2);
            const Model::BoolExprArgs sorder(orders.begin(), orders.end());
            std::vector<int> fst, snd;
            for (int j = 0; j < m; j++)
                for (int i1 = 0; i1 < n; i1++)
                    for (int i2 = i1 + 1; i2 < n; i2++) {
                        int a = by_machine[j * n + i1], b = by_machine[j * n + i2];
                        if (duration[a] <= duration[b])
                            std::swap(a, b);
                        order(model, start[a], duration[a], start[b], duration[b], sorder[fst.size()]);
                        fst.push_back(a);
                        snd.push_back(b);
                    }
            BoolVarBranch select =
                BOOL_VAR_MERIT_MAX(order_merit(model, opt, start, sorder, fst, snd), tie_limit(opt.tbf()));
            if (opt.tbf() > 0.0)
                branch(model, sorder, tiebreak(select, BOOL_VAR_RND(opt.rnd())), BOOL_VAL_MIN());
            else
                branch(model, sorder, select, BOOL_VAL_MIN());
            assign(model, start, INT_VAR_MIN_MIN(), INT_ASSIGN_MIN());
        }
        if (solving)
            assign(model, makespan, INT_ASSIGN_MIN());
        minimize(model, makespan);
        return model;
    }

    Built
    compile_model(const JobShopOptions& opt, Model model, Model::IntRefArray start, IntRef makespan) {
        CompiledModel compiled = std::move(model).compile(opt.model_compile_options());
        return {compiled.root(), start, makespan};
    }

    int
    cost(const ModelSpace& root, IntRef makespan) {
        return root.var(makespan).val();
    }

    void
    print_solution(const JobShopOptions& opt, const ModelSpace& root, Model::IntRefArray start, IntRef makespan) {
        const Spec spec(opt);
        std::cout << "\t\t" << spec.name() << " [makespan: " << root.var(makespan) << "]" << '\n';
        if (opt.verbose()) {
            for (int i = 0; i < spec.jobs(); i++) {
                std::cout << "\t\t\t[" << i << "]: ";
                for (int j = 0; j < spec.machines(); j++)
                    std::cout << root.var(start[step_index(i, j, spec.machines())]) << "  ";
                std::cout << '\n';
            }
        }
        std::cout << std::flush;
    }

    void
    print(const Search::Statistics& stat, bool restart) {
        std::cout << "\t\t\tnodes:      " << stat.node << '\n' << "\t\t\tfailures:   " << stat.fail << '\n';
        if (restart)
            std::cout << "\t\t\trestarts:   " << stat.restart << '\n' << "\t\t\tno-goods:   " << stat.nogood << '\n';
        std::cout << "\t\t\tpeak depth: " << stat.depth << '\n';
    }

    class FailTimeStop : public Search::Stop {
        Search::FailStop failures;
        Search::TimeStop time;

    public:
        FailTimeStop(unsigned int fail, unsigned int milliseconds) : failures(fail), time(milliseconds) {}
        bool
        stop(const Search::Statistics& stat, const Search::Options& options) override {
            return failures.stop(stat, options) || time.stop(stat, options);
        }
        bool
        timed_out(const Search::Statistics& stat, const Search::Options& options) {
            return time.stop(stat, options);
        }
    };

    Search::Options
    search_options(const JobShopOptions& opt) {
        Search::Options options;
        options.clone = false;
        options.threads = opt.threads();
        options.c_d = opt.c_d();
        options.a_d = opt.a_d();
        options.nogoods_limit = opt.nogoods() ? opt.nogoods_limit() : 0U;
        return options;
    }

    void
    solve_model(const JobShopOptions& opt) {
        if (opt.model_inspection()) {
            // Inspect the model of the adjusting phase, which the search solves.
            Model::IntRefArray start;
            IntRef makespan;
            inspect_model(opt, job_shop_model(opt, true, start, makespan));
            return;
        }
        Rnd rnd = opt.rnd();
        Support::Timer timer;
        timer.start();
        Model::IntRefArray initial_start;
        IntRef initial_makespan;
        Model initial_model = job_shop_model(opt, false, initial_start, initial_makespan);
        Built initial = compile_model(opt, std::move(initial_model), initial_start, initial_makespan);
        if (initial.root->status() != SS_SOLVED) {
            std::cerr << "Error: has no solution..." << '\n';
            return;
        }
        int l = initial.root->var(initial.makespan).min();
        int u = initial.root->var(initial.makespan).max();
        // Whether a solution with makespan u has been printed
        bool found = false;
        Search::Statistics probing;
        FailTimeStop probe_stop(opt.fail_probe(), opt.time_probe());
        Search::Options probe_options = search_options(opt);
        probe_options.stop = &probe_stop;
        bool probe_stopped = false;
        std::cout << "\tProbing..." << '\n' << "\t\tBounds: [" << l << "," << u << "]" << '\n' << std::flush;
        for (unsigned int p = 0; p < opt.probes(); p++) {
            ModelSpace* trial = initial.root->clone();
            IntVarArgs starts(initial.start.size());
            for (std::size_t i = 0; i < initial.start.size(); i++)
                starts[i] = trial->var(initial.start[i]);
            switch (p) {
            case 0U:
                branch(*trial, starts, INT_VAR_MIN_MIN(), INT_VAL_MIN());
                break;
            case 1U:
                branch(*trial, starts, INT_VAR_MAX_MIN(), INT_VAL_MIN());
                break;
            case 2U:
                branch(*trial, starts, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
                break;
            case 3U:
                branch(*trial, starts, tiebreak(INT_VAR_MIN_MIN(), INT_VAR_RND(rnd.split(p))), INT_VAL_MIN());
                break;
            case 4U:
                branch(*trial, starts, tiebreak(INT_VAR_MAX_MIN(), INT_VAR_RND(rnd.split(p))), INT_VAL_MIN());
                break;
            default:
                branch(*trial, starts, INT_VAR_RND(rnd.split(p)), (p & 1U) ? INT_VAL_MIN() : INT_VAL_SPLIT_MIN());
                break;
            }
            assign(*trial, trial->var(initial.makespan), INT_ASSIGN_MIN());
            DFS<ModelSpace> dfs(trial, probe_options);
            std::unique_ptr<ModelSpace> solution(dfs.next());
            probing += dfs.statistics();
            if (solution && (!found || u > cost(*solution, initial.makespan))) {
                found = true;
                u = cost(*solution, initial.makespan);
                print_solution(opt, *solution, initial.start, initial.makespan);
            }
            if (!solution && probe_stop.timed_out(dfs.statistics(), probe_options)) {
                probe_stopped = true;
                break;
            }
        }
        print(probing, false);
        std::cout << "\t\t\truntime:    ";
        Driver::stop(timer, std::cout);
        std::cout << '\n' << std::flush;
        if (probe_stopped)
            std::cout << "\t\t\t\tstopped due to time-out..." << '\n' << std::flush;
        std::cout << '\n' << "\tAdjusting..." << '\n' << std::flush;
        Model::IntRefArray master_start;
        IntRef master_makespan;
        Model master_model = job_shop_model(opt, true, master_start, master_makespan);
        Built master = compile_model(opt, std::move(master_model), master_start, master_makespan);
        if (master.root->status() == SS_FAILED) {
            std::cerr << "Error: has no solution..." << '\n';
            return;
        }
        Search::Statistics adjusting;
        timer.start();
        Search::Options adjust_options = search_options(opt);
        std::unique_ptr<Driver::CombinedStop> adjust_stop(static_cast<Driver::CombinedStop*>(
            Driver::CombinedStop::create(opt.node_adjust(), 0U, opt.time_adjust(), 0U, false)));
        adjust_options.stop = adjust_stop.get();
        bool adjust_stopped = false;
        int adjust_stop_reason = 0;
        // Invariant: there is a solution with makespan u, and none below l
        while (l < u || !found) {
            std::cout << "\t\tBounds: [" << l << "," << u << "]" << '\n' << std::flush;
            ModelSpace* trial = master.root->clone();
            const int middle = (l + u) / 2;
            rel(*trial, trial->var(master.makespan) >= l);
            rel(*trial, trial->var(master.makespan) <= middle);
            adjust_options.cutoff =
                Search::Cutoff::geometric(JobShopConfig::restart_scale, JobShopConfig::restart_base);
            RBS<ModelSpace, DFS> rbs(trial, adjust_options);
            std::unique_ptr<ModelSpace> solution(rbs.next());
            adjusting += rbs.statistics();
            if (solution) {
                found = true;
                u = cost(*solution, master.makespan);
                print_solution(opt, *solution, master.start, master.makespan);
            } else if (rbs.end_reason() == Search::EndReason::Exhausted) {
                l = middle + 1;
            } else {
                // Stopped, or ended without proving that no solution exists
                adjust_stopped = true;
                adjust_stop_reason = adjust_stop->reason(rbs.statistics(), adjust_options);
                break;
            }
        }
        print(adjusting, true);
        std::cout << "\t\t\truntime:    ";
        Driver::stop(timer, std::cout);
        std::cout << '\n' << std::flush;
        if (adjust_stopped) {
            if (adjust_stop_reason & Driver::CombinedStop::SR_NODE)
                std::cout << "\t\t\t\tstopped due to node limit..." << '\n' << std::flush;
            if (adjust_stop_reason & Driver::CombinedStop::SR_TIME)
                std::cout << "\t\t\t\tstopped due to time-out..." << '\n' << std::flush;
        }
        if (l == u && found) {
            std::cout << '\n' << "\tFound best solution and proved optimality." << '\n' << std::flush;
            return;
        }
        rel(*master.root, master.root->var(master.makespan) >= l);
        rel(*master.root, master.root->var(master.makespan), found ? IRT_LT : IRT_LQ, u);
        timer.start();
        std::cout << '\n' << "\tSolving..." << '\n' << std::flush;
        Search::Options solve_options = search_options(opt);
        std::unique_ptr<Search::Stop> solve_stop;
        if (opt.time_solve() > 0U) {
            solve_stop.reset(Search::Stop::time(opt.time_solve()));
            solve_options.stop = solve_stop.get();
        }
        solve_options.cutoff = Search::Cutoff::geometric(JobShopConfig::restart_scale, JobShopConfig::restart_base);
        RBS<ModelSpace, BAB> rbs(master.root.release(), solve_options);
        while (ModelSpace* raw = rbs.next()) {
            std::unique_ptr<ModelSpace> solution(raw);
            u = cost(*solution, master.makespan);
            print_solution(opt, *solution, master.start, master.makespan);
        }
        print(rbs.statistics(), true);
        std::cout << "\t\t\truntime:    ";
        Driver::stop(timer, std::cout);
        std::cout << '\n' << std::flush;
        if (rbs.end_reason() != Search::EndReason::Exhausted) {
            std::cout << "\t\t\t\tstopped due to time-out..." << '\n' << '\n' << "\tSolution at most ";
            const double gap = (static_cast<double>(u - l + 1) / u) * 100.0;
            std::cout << std::setprecision(2) << gap << "% away from optimum." << '\n' << std::flush;
        } else {
            std::cout << '\n' << "\tFound best solution and proved optimality." << '\n' << std::flush;
        }
    }

} // namespace

/** \brief Main-function
 *  \relates JobShop
 */
int
main(int argc, char* argv[]) {
    JobShopOptions opt("JobShop");

    opt.branching(BRANCH_AFC);
    opt.branching(BRANCH_AFC, "afc");
    opt.branching(BRANCH_ACTION, "action");
    opt.branching(BRANCH_CHB, "chb");

    opt.propagation(PROP_UNARY);
    opt.propagation(PROP_ORDER, "order");
    opt.propagation(PROP_UNARY, "unary");

    opt.instance("ft06");

    opt.restart_base(JobShopConfig::restart_base);
    opt.restart_scale(JobShopConfig::restart_scale);
    opt.nogoods(true);

    opt.parse(argc, argv);
    try {
        if (!Spec(opt).valid()) {
            std::cerr << "Error: unknown instance" << '\n';
            return 1;
        }
    } catch (const Instance::Error& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    solve_model(opt);
    return 0;
}

#include "job-shop-instances.hpp"

// STATISTICS: example-any
