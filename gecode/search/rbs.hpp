/* -*- mode: C++; c-basic-offset: 2; indent-tabs-mode: nil -*- */
/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2014
 *     Guido Tack, 2012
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

#include <gecode/search/support.hh>
#include <gecode/search/seq/dead.hh>
#include <memory>

namespace Gecode { namespace Search { namespace Seq {

  /// Create stop object
  GECODE_SEARCH_EXPORT Stop*
  rbsstop(Stop* so);

  /// Create restart engine whose first slave search yields valid no-goods
  GECODE_SEARCH_EXPORT Engine*
  rbsengine(Space* master, Stop* stop, Engine* slave,
            const Search::Statistics& stat, const Options& opt,
            bool best);

  /**
   * \brief Create restart engine
   *
   * The value \a complete is the result of the slave configuration of the
   * space explored by the first engine \a slave. It only determines whether
   * the no-goods of that search hold in the master.
   */
  GECODE_SEARCH_EXPORT Engine*
  rbsengine(Space* master, Stop* stop, Engine* slave,
            const Search::Statistics& stat, const Options& opt,
            bool best, bool complete);

}}}

namespace Gecode { namespace Search {

  /**
   * \brief A RBS engine builder
   *
   * The builder owns the cutoff until it has built an engine, which then
   * owns it.
   */
  template<class T, template<class> class E>
  class RbsBuilder : public Builder {
    using Builder::opt;
    /// Whether an engine was built, which then owns the cutoff
    mutable bool built;
  public:
    /// The constructor
    RbsBuilder(const Options& opt);
    /// The actual build function
    virtual Engine* operator() (Space* s) const;
    /// Delete the cutoff unless an engine was built
    virtual ~RbsBuilder(void);
  };

  template<class T, template<class> class E>
  inline
  RbsBuilder<T,E>::RbsBuilder(const Options& opt)
    : Builder(opt,E<T>::best), built(false) {}

  template<class T, template<class> class E>
  Engine*
  RbsBuilder<T,E>::operator() (Space* s) const {
    // The cutoff stays with the builder if building throws, as RBS::RBS()
    // leaves it to the caller
    Engine* e = build<T,RBS<T,E> >(s,opt);
    built = true;
    return e;
  }

  template<class T, template<class> class E>
  RbsBuilder<T,E>::~RbsBuilder(void) {
    if (!built)
      delete opt.cutoff;
  }

}}

namespace Gecode {

  template<class T, template<class> class E>
  inline
  RBS<T,E>::RBS(T* s, const Search::Options& m_opt) {
    if (m_opt.cutoff == nullptr)
      throw Search::UninitializedCutoff("RBS::RBS");
    Search::Options e_opt(m_opt.expand());
    Search::Statistics stat;
    std::unique_ptr<Search::Stop> stop(Search::Seq::rbsstop(m_opt.stop));
    e_opt.stop = stop.get();
    // Retain the seed while a potentially nested builder owns its clone.
    e_opt.clone = true;
    Search::WrapTraceRecorder::engine(e_opt.tracer,
                                      SearchTracer::EngineType::RBS, 1U);
    if (s->status(stat) == SS_FAILED) {
      stat.fail++;
      if (!m_opt.clone)
        delete s;
      e = Search::Seq::dead(e_opt, stat);
      // The engine owns the cutoff, but a dead engine does not take it
      delete m_opt.cutoff;
    } else {
      std::unique_ptr<Space> master(m_opt.clone ? s->clone() : s);
      std::unique_ptr<Space> slave(master->clone());
      MetaInfo mi(0,MetaInfo::RR_INIT,0,0,nullptr,NoGoods::eng);
      bool complete = slave->slave(mi);
      master->reserve_brancher_ids(*slave);
      std::unique_ptr<Search::Engine> leaf(
        Search::build<T,E>(slave.get(),e_opt));
      e = Search::Seq::rbsengine(master.get(),stop.get(),leaf.get(),
                                stat,m_opt,E<T>::best,complete);
      master.release();
      stop.release();
      leaf.release();
    }
  }


  template<class T, template<class> class E>
  inline T*
  rbs(T* s, const Search::Options& o) {
    RBS<T,E> r(s,o);
    return r.next();
  }

  template<class T, template<class> class E>
  SEB
  rbs(const Search::Options& o) {
    if (o.cutoff == nullptr)
      throw Search::UninitializedCutoff("rbs");
    return new Search::RbsBuilder<T,E>(o);
  }


}

// STATISTICS: search-seq
