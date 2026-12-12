/* -*- mode: C++; c-basic-offset: 2; indent-tabs-mode: nil -*- */
/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2015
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

#include <cmath>
#include <algorithm>
#include <memory>
#include <gecode/search/worker-control.hh>

namespace Gecode { namespace Search {

  /// Dispose partially constructed portfolio assets
  forceinline void
  pbscleanup(Engine** slaves, Stop** stops, unsigned int n_slaves,
             Space* master) {
    for (unsigned int i=0U; i<n_slaves; i++) {
      delete slaves[i];
      delete stops[i];
    }
    delete master;
  }

  /// Dispose builders consumed by an explicit portfolio
  forceinline void
  pbscleanup(SEBs& sebs) {
    for (int i=0; i<sebs.size(); i++)
      delete sebs[i];
  }

  /**
   * \brief Run master() on the master \a master of a portfolio and
   *        propagate it
   *
   * Return whether the portfolio must be built. Otherwise the master has
   * failed and \a master is deleted. If master() or status() throws,
   * \a master is deleted as well.
   */
  template<class T>
  bool
  pbs_start(T* master, Statistics& stat) {
    std::unique_ptr<T> owned(master);
    (void) master->master(0);
    if (master->status(stat) == SS_FAILED) {
      stat.fail++;
      return false;
    }
    (void) owned.release();
    return true;
  }

  /// Validate worker-control placement for a homogeneous portfolio
  forceinline void
  pbscontrol(const Options& opt) {
    if ((opt.assets > 1U) &&
        opt.worker_control.engaged())
      throw WorkerControlInUse("PBS::PBS");
  }

  /// Return the number of explicit builders admitted by this portfolio
  forceinline int
  pbsadmitted(const SEBs& sebs, const Options& opt) {
#ifdef GECODE_HAS_THREADS
    if (opt.threads > 1.0)
      return std::min(static_cast<int>(opt.threads),sebs.size());
#endif
    return sebs.size();
  }

  /// Validate worker-control placement for an explicit portfolio
  forceinline void
  pbscontrol(const SEBs& sebs, const Options& opt) {
    if (opt.worker_control.engaged())
      throw WorkerControlInUse("PBS::PBS");
#ifdef GECODE_HAS_THREADS
    const bool parallel = opt.threads > 1.0;
#else
    const bool parallel = false;
#endif
    int admitted = pbsadmitted(sebs,opt);
    for (int i=0; i<admitted; i++) {
      const WorkerControl& x = sebs[i]->options().worker_control;
      if (!x.engaged())
        continue;
      // Sequential PBS cannot move past an asset blocked by a pause request.
      if (!parallel)
        throw WorkerControlInUse("PBS::PBS");
      for (int j=0; j<i; j++) {
        const WorkerControl& y = sebs[j]->options().worker_control;
        if (y.engaged() &&
            WorkerControlAccess::same_identity(x,y))
          throw WorkerControlInUse("PBS::PBS");
      }
    }
  }

  /**
   * \brief Whether engine \a E takes ownership of the cutoff in its options
   * \internal
   */
  template<class E>
  struct PbsOwnsCutoff {
    static constexpr bool value = false;
  };

  /**
   * \brief Restart-based search takes ownership of the cutoff
   * \internal
   */
  template<class T, template<class> class E>
  struct PbsOwnsCutoff<RBS<T,E> > {
    static constexpr bool value = true;
  };

  /**
   * \brief A portfolio takes ownership of the cutoff if its assets do
   * \internal
   */
  template<class T, template<class> class E>
  struct PbsOwnsCutoff<PBS<T,E> > {
    static constexpr bool value = PbsOwnsCutoff<E<T> >::value;
  };

  /**
   * \brief Cutoff sequence shared by the assets of a portfolio
   *
   * A cutoff cannot be copied, so the assets of a portfolio that each take
   * ownership of a cutoff get a PbsCutoff each, drawing from one sequence.
   * The sequence is disposed with the last PbsCutoff and the reference held
   * while the portfolio is built. The original cutoff is disposed as well
   * only if building has succeeded, otherwise it stays with the caller.
   *
   * \internal
   */
  class PbsCutoffs : public HeapAllocated {
  public:
    /// Mutex protecting the sequence, assets can run in parallel
    Support::Mutex m;
    /// The shared cutoff sequence
    Cutoff* c;
    /// Number of references
    unsigned int n;
    /// Whether the cutoff sequence is disposed with the last reference
    bool owner;
    /// Initialize for cutoff \a c0 with the reference held while building
    PbsCutoffs(Cutoff* c0) : c(c0), n(1U), owner(false) {}
    /// Release a reference
    static void release(PbsCutoffs* s) {
      bool last;
      {
        Support::Lock lock(s->m);
        last = (--s->n == 0U);
      }
      if (last) {
        if (s->owner)
          delete s->c;
        delete s;
      }
    }
  };

  /**
   * \brief Cutoff of a portfolio asset, the assets share the sequence of values
   * \internal
   */
  class PbsCutoff : public Cutoff {
  protected:
    /// The shared sequence
    PbsCutoffs* s;
    /// The current cutoff value of this asset
    unsigned long long int v;
  public:
    /// Initialize as a new reference to \a s0
    PbsCutoff(PbsCutoffs* s0) : s(s0) {
      Support::Lock lock(s->m);
      v = (*s->c)();
      s->n++;
    }
    /// Return the current cutoff value
    unsigned long long int operator ()(void) const override {
      return v;
    }
    /// Take the next value of the shared sequence and return it
    unsigned long long int operator ++(void) override {
      Support::Lock lock(s->m);
      v = ++(*s->c);
      return v;
    }
    /// Release the reference to the shared sequence
    ~PbsCutoff(void) override {
      PbsCutoffs::release(s);
    }
  };

  /**
   * \brief Return the cutoffs shared by the assets of a portfolio
   *
   * Returns nullptr if the assets of engine \a E do not take ownership of
   * the cutoff in \a opt, or if there are fewer than two assets.
   *
   * \internal
   */
  template<class E>
  forceinline PbsCutoffs*
  make_pbs_cutoffs(const Options& opt, unsigned int n_slaves) {
    if (!PbsOwnsCutoff<E>::value || (opt.cutoff == nullptr) ||
        (n_slaves < 2U))
      return nullptr;
    return new PbsCutoffs(opt.cutoff);
  }

  /**
   * \brief Release the cutoffs \a cs held while building
   *
   * The flag \a built tells whether building has succeeded.
   *
   * \internal
   */
  forceinline void
  release_pbs_cutoffs(PbsCutoffs* cs, bool built) {
    if (cs == nullptr)
      return;
    {
      Support::Lock lock(cs->m);
      cs->owner = built;
    }
    PbsCutoffs::release(cs);
  }

  /// A PBS engine builder
  template<class T, template<class> class E>
  class PbsBuilder : public Builder {
    using Builder::opt;
  public:
    /// The constructor
    PbsBuilder(const Options& opt);
    /// The actual build function
    virtual Engine* operator() (Space* s) const;
  };

  template<class T, template<class> class E>
  inline
  PbsBuilder<T,E>::PbsBuilder(const Options& opt)
    : Builder(opt,E<T>::best) {}

  template<class T, template<class> class E>
  Engine*
  PbsBuilder<T,E>::operator() (Space* s) const {
    return build<T,PBS<T,E> >(s,opt);
  }

}}

#include <gecode/search/seq/dead.hh>

namespace Gecode { namespace Search { namespace Seq {

  /// Create stop object
  GECODE_SEARCH_EXPORT Stop*
  pbsstop(Stop* so);

  /// Create stop object for builder stop \a so and portfolio stop \a po
  GECODE_SEARCH_EXPORT Stop*
  pbsstop(Stop* so, Stop* po);

  /// Create sequential portfolio engine
  GECODE_SEARCH_EXPORT Engine*
  pbsengine(Engine** slaves, Stop** stops, unsigned int n_slaves,
            const Statistics& stat, const Search::Options& opt, bool best);

}}}

namespace Gecode { namespace Search { namespace Par {

  /// Create stop object
  GECODE_SEARCH_EXPORT Stop*
  pbsstop(Stop* so, const WorkerControl& control);

  /// Create stop object for builder stop \a so and portfolio stop \a po
  GECODE_SEARCH_EXPORT Stop*
  pbsstop(Stop* so, Stop* po, const WorkerControl& control);

  /// Create parallel portfolio engine
  GECODE_SEARCH_EXPORT Engine*
  pbsengine(Engine** slaves, Stop** stops, unsigned int n_slaves,
            const Statistics& stat, bool best);

}}}

namespace Gecode { namespace Search {

  template<class T, template<class> class E>
  Engine*
  pbsseq(T* master, const Search::Statistics& stat, Options& opt) {
    Stop* stop = opt.stop;
    // Retain each seed: a throwing nested builder may consume its own clone.
    opt.clone = true;
    Region r;

    // In case there are more threads than assets requested
    opt.threads = std::max(floor(opt.threads /
                                 static_cast<double>(opt.assets)),1.0);

    unsigned int n_slaves = opt.assets;
    Engine** slaves = r.alloc<Engine*>(n_slaves);
    Stop** stops = r.alloc<Stop*>(n_slaves);
    for (unsigned int i=0U; i<n_slaves; i++) {
      slaves[i] = nullptr;
      stops[i] = nullptr;
    }

    WrapTraceRecorder::engine(opt.tracer,
                              SearchTracer::EngineType::PBS, n_slaves);

    Space* unowned_master = master;
    PbsCutoffs* cutoffs = make_pbs_cutoffs<E<T> >(opt,n_slaves);
    try {
      for (unsigned int i=0U; i<n_slaves; i++) {
        opt.stop = stops[i] = Seq::pbsstop(stop);
        std::unique_ptr<Space> slave((i == n_slaves-1) ?
                                     master : master->clone());
        if (slave.get() == master)
          unowned_master = nullptr;
        (void) slave->slave(i);
        std::unique_ptr<Cutoff> cutoff;
        if (cutoffs != nullptr) {
          cutoff.reset(new PbsCutoff(cutoffs));
          opt.cutoff = cutoff.get();
        }
        slaves[i] = build<T,E>(slave.get(),opt);
        // The asset owns its cutoff
        (void) cutoff.release();
      }
      Engine* e = Seq::pbsengine(
        slaves,stops,n_slaves,stat,opt,E<T>::best);
      release_pbs_cutoffs(cutoffs,true);
      return e;
    } catch (...) {
      pbscleanup(slaves,stops,n_slaves,unowned_master);
      release_pbs_cutoffs(cutoffs,false);
      throw;
    }
  }

  template<class T, template<class> class E>
  Engine*
  pbsseq(T* master, SEBs& sebs,
             const Search::Statistics& stat, Options& opt, bool best) {
    Region r;

    int n_slaves = sebs.size();
    Engine** slaves = r.alloc<Engine*>(n_slaves);
    Stop** stops = r.alloc<Stop*>(n_slaves);
    for (int i=0; i<n_slaves; i++) {
      slaves[i] = nullptr;
      stops[i] = nullptr;
    }

    WrapTraceRecorder::engine(opt.tracer,
                              SearchTracer::EngineType::PBS,
                              static_cast<unsigned int>(n_slaves));

    Space* unowned_master = master;
    bool builders_owned = true;
    try {
      for (int i=0; i<n_slaves; i++) {
        // Re-configure slave options, the portfolio stop applies as well
        stops[i] = Seq::pbsstop(sebs[i]->options().stop,opt.stop);
        sebs[i]->options().stop  = stops[i];
        sebs[i]->options().clone = true;
        std::unique_ptr<Space> slave((i == n_slaves-1) ?
                                     master : master->clone());
        if (slave.get() == master)
          unowned_master = nullptr;
        (void) slave->slave(static_cast<unsigned int>(i));
        slaves[i] = (*sebs[i])(slave.get());
      }
      pbscleanup(sebs);
      builders_owned = false;
      return Seq::pbsengine(
        slaves,stops,static_cast<unsigned int>(n_slaves),stat,opt,best);
    } catch (...) {
      if (builders_owned)
        pbscleanup(sebs);
      pbscleanup(slaves,stops,static_cast<unsigned int>(n_slaves),
                 unowned_master);
      throw;
    }
  }

#ifdef GECODE_HAS_THREADS

  template<class T, template<class> class E>
  Engine*
  pbspar(T* master, const Search::Statistics& stat, Options& opt) {
    Stop* stop = opt.stop;
    // Retain each seed: a throwing nested builder may consume its own clone.
    opt.clone = true;
    Region r;

    // Limit the number of slaves to the number of threads
    unsigned int n_slaves = std::min(static_cast<unsigned int>(opt.threads),
                                       opt.assets);
    // Redistribute additional threads to slaves
    opt.threads = floor(opt.threads / static_cast<double>(n_slaves));

    WrapTraceRecorder::engine(opt.tracer,
                              SearchTracer::EngineType::PBS, n_slaves);

    Engine** slaves = r.alloc<Engine*>(n_slaves);
    Stop** stops = r.alloc<Stop*>(n_slaves);
    for (unsigned int i=0U; i<n_slaves; i++) {
      slaves[i] = nullptr;
      stops[i] = nullptr;
    }

    Space* unowned_master = master;
    PbsCutoffs* cutoffs = make_pbs_cutoffs<E<T> >(opt,n_slaves);
    try {
      for (unsigned int i=0U; i<n_slaves; i++) {
        opt.stop = stops[i] = Par::pbsstop(stop,opt.worker_control);
        std::unique_ptr<Space> slave((i == n_slaves-1) ?
                                     master : master->clone());
        if (slave.get() == master)
          unowned_master = nullptr;
        (void) slave->slave(static_cast<unsigned int>(i));
        std::unique_ptr<Cutoff> cutoff;
        if (cutoffs != nullptr) {
          cutoff.reset(new PbsCutoff(cutoffs));
          opt.cutoff = cutoff.get();
        }
        slaves[i] = build<T,E>(slave.get(),opt);
        // The asset owns its cutoff
        (void) cutoff.release();
      }
      Engine* e = Par::pbsengine(slaves,stops,n_slaves,stat,E<T>::best);
      release_pbs_cutoffs(cutoffs,true);
      return e;
    } catch (...) {
      pbscleanup(slaves,stops,n_slaves,unowned_master);
      release_pbs_cutoffs(cutoffs,false);
      throw;
    }
  }

  template<class T, template<class> class E>
  Engine*
  pbspar(T* master, SEBs& sebs,
         const Search::Statistics& stat, Options& opt, bool best) {
    Region r;

    // Limit the number of slaves to the number of threads
    int n_slaves = std::min(static_cast<int>(opt.threads),
                              sebs.size());

    WrapTraceRecorder::engine(opt.tracer,
                              SearchTracer::EngineType::PBS,
                              static_cast<unsigned int>(n_slaves));

    Engine** slaves = r.alloc<Engine*>(n_slaves);
    Stop** stops = r.alloc<Stop*>(n_slaves);
    for (int i=0; i<n_slaves; i++) {
      slaves[i] = nullptr;
      stops[i] = nullptr;
    }

    Space* unowned_master = master;
    bool builders_owned = true;
    try {
      for (int i=0; i<n_slaves; i++) {
        // Re-configure slave options, the portfolio stop applies as well
        stops[i] = Par::pbsstop(sebs[i]->options().stop,opt.stop,
                                sebs[i]->options().worker_control);
        sebs[i]->options().stop  = stops[i];
        sebs[i]->options().clone = true;
        std::unique_ptr<Space> slave((i == n_slaves-1) ?
                                     master : master->clone());
        if (slave.get() == master)
          unowned_master = nullptr;
        (void) slave->slave(static_cast<unsigned int>(i));
        slaves[i] = (*sebs[i])(slave.get());
      }
      pbscleanup(sebs);
      builders_owned = false;
      return Par::pbsengine(
        slaves,stops,static_cast<unsigned int>(n_slaves),stat,best);
    } catch (...) {
      if (builders_owned)
        pbscleanup(sebs);
      pbscleanup(slaves,stops,static_cast<unsigned int>(n_slaves),
                 unowned_master);
      throw;
    }
  }

#endif

}}

namespace Gecode {

  template<class T, template<class> class E>
  PBS<T,E>::PBS(T* s, const Search::Options& o) {
    Search::Options opt(o.expand());

    if (opt.assets == 0)
      throw Search::NoAssets("PBS::PBS");
    Search::pbscontrol(opt);

    Search::Statistics stat;

    if (s->status(stat) == SS_FAILED) {
      stat.fail++;
      if (!opt.clone)
        delete s;
      e = Search::Seq::dead(opt,stat);
      /*
       * The assets would own the cutoff, but a dead engine does not take
       * it. This includes the cutoff of an outer portfolio when this is
       * one of its assets.
       */
      if (Search::PbsOwnsCutoff<E<T> >::value)
        delete opt.cutoff;
      return;
    }

    // Check whether a clone must be used
    T* master = opt.clone ?
      dynamic_cast<T*>(s->clone()) : s;
    opt.clone = false;

    // Always execute master function
    if (!Search::pbs_start(master,stat)) {
      e = Search::Seq::dead(opt,stat);
      if (Search::PbsOwnsCutoff<E<T> >::value)
        delete opt.cutoff;
      return;
    }

    // No need to create a portfolio engine but must run slave function
    if (o.assets == 1) {
      std::unique_ptr<T> seed(master);
      (void) master->slave(0);
      // Retain the seed if a nested builder rejects its worker control.
      opt.clone = true;
      e = Search::build<T,E>(seed.get(),opt);
      return;
    }

#ifdef GECODE_HAS_THREADS
    if (opt.threads > 1.0)
      e = Search::pbspar<T,E>(master,stat,opt);
    else
#endif
      e = Search::pbsseq<T,E>(master,stat,opt);
  }

  template<class T, template<class> class E>
  void
  PBS<T,E>::build(T* s, SEBs& sebs, const Search::Options& o) {
    Search::Options opt(o.expand());
    Search::pbscontrol(sebs,opt);

    // Check whether all sebs do either best solution search or not
    bool best;
    {
      int b = 0;
      for (int i=0; i<sebs.size(); i++)
        b += sebs[i]->best() ? 1 : 0;
      if ((b > 0) && (b < sebs.size()))
        throw Search::MixedBest("PBS::PBS");
      best = (b == sebs.size());
    }

    Search::Statistics stat;

    if (s->status(stat) == SS_FAILED) {
      stat.fail++;
      if (!opt.clone)
        delete s;
      Search::pbscleanup(sebs);
      e = Search::Seq::dead(opt,stat);
      return;
    }

    // Check whether a clone must be used
    T* master = opt.clone ?
      dynamic_cast<T*>(s->clone()) : s;
    opt.clone = false;

    // Always execute master function
    bool started;
    try {
      started = Search::pbs_start(master,stat);
    } catch (...) {
      Search::pbscleanup(sebs);
      throw;
    }
    if (!started) {
      Search::pbscleanup(sebs);
      e = Search::Seq::dead(opt,stat);
      return;
    }

#ifdef GECODE_HAS_THREADS
    if (opt.threads > 1.0)
      e = Search::pbspar<T,E>(master,sebs,stat,opt,best);
    else
#endif
      e = Search::pbsseq<T,E>(master,sebs,stat,opt,best);
  }

  template<class T, template<class> class E>
  inline
  PBS<T,E>::PBS(T* s, SEBs& sebs, const Search::Options& o) {
    build(s,sebs,o);
  }

  template<class T, template<class> class E>
  inline void
  PBS<T,E>::constrain(const T& b) {
    e->constrain(b);
  }

  template<class T, template<class> class E>
  inline T*
  pbs(T* s, const Search::Options& o) {
    PBS<T,E> r(s,o);
    return r.next();
  }

  template<class T, template<class> class E>
  inline SEB
  pbs(const Search::Options& o) {
    return new Search::PbsBuilder<T,E>(o);
  }

}

// STATISTICS: search-other
