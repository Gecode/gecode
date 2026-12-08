/*
 *  Main author:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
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
 */

#ifndef GECODE_SEARCH_COMPLETION_HH
#define GECODE_SEARCH_COMPLETION_HH

#include <gecode/search.hh>
#include <atomic>
#include <memory>

namespace Gecode::Search {

    /**
     * \brief Brancher that fails unless a nested DFS finds a completion
     *
     * A subclass implements trial(), which returns a clone with ordinary
     * branching, and status(), which reads done and suppressed. The nested
     * search runs in Brancher::prepare under the caller's stop object, and
     * restarts after Space::invalidate_branchers. Each invalidation gives a
     * fresh revision, so a choice replayed under another restriction than the
     * one it was computed under prepares again.
     */
    class Completion : public Brancher {
        struct Pending : Stop {
            std::unique_ptr<DFS<Space>> engine;
            Statistics published;
            Statistics* caller;
            const Options* options;

            Pending() : caller(nullptr), options(nullptr) {}

            Statistics
            delta(const Statistics& s) const {
                Statistics d = s;
                d.node -= published.node;
                d.fail -= published.fail;
                d.propagate -= published.propagate;
                d.restart -= published.restart;
                d.nogood -= published.nogood;
                // Depth is the maximum constituent depth, as in operator+=.
                return d;
            }
            bool
            stop(const Statistics& s, const Options&) override {
                if (!options || !options->stop)
                    return false;
                Statistics total = *caller;
                total += delta(s);
                return options->stop->stop(total, *options);
            }
            void
            publish() {
                if (engine && caller) {
                    Statistics s = engine->statistics();
                    *caller += delta(s);
                    published = s;
                }
            }
        };
        Pending* pending;
        enum class Result { Unset, Found, Exhausted } result;
        unsigned long long revision;

        /// Return a revision that no earlier invalidation has produced.
        static unsigned long long
        fresh_revision() {
            static std::atomic<unsigned long long> last{0};
            return last.fetch_add(1, std::memory_order_relaxed) + 1;
        }

    protected:
        bool done;
        bool suppressed;

        Completion(Home home)
            : Brancher(home), pending(nullptr), result(Result::Unset), revision(0), done(false), suppressed(false) {
            static_cast<Space&>(home).retain_branchers();
            home.notice(*this, AP_DISPOSE, false);
        }
        Completion(Space& home, Completion& b)
            : Brancher(home, b), pending(nullptr), result(b.result), revision(b.revision), done(b.done),
              suppressed(b.suppressed) {}

        /// Clone the trial root and post its ordinary completion branching.
        virtual Space* trial(Space& home) = 0;

        class CompletionChoice : public Choice {
        public:
            bool fail;
            unsigned long long revision;
            CompletionChoice(const Brancher& b, bool f, unsigned long long r) : Choice(b, 1), fail(f), revision(r) {}
            size_t
            size() const {
                return sizeof(*this);
            }
            void
            archive(Archive& e) const override {
                Choice::archive(e);
                e.put(fail);
                e.put(static_cast<unsigned int>(revision >> 32));
                e.put(static_cast<unsigned int>(revision));
            }
        };

    public:
        bool
        retained() const override {
            return !suppressed;
        }
        void
        invalidate(Space&) override {
            delete pending;
            pending = nullptr;
            result = Result::Unset;
            done = false;
            revision = fresh_revision();
        }
        bool
        prepare(Space& home, Statistics& stat, const Options& options) override {
            if (result != Result::Unset)
                return true;
            if (options.stop && options.stop->stop(stat, options))
                return false;
            if (!pending)
                pending = new Pending;
            pending->caller = &stat;
            pending->options = &options;
            try {
                if (!pending->engine) {
                    Options o = options;
                    o.clone = false;
                    o.threads = 1;
                    o.stop = pending;
                    o.tracer = nullptr;
                    // A worker control attaches to one engine only, the outer one.
                    o.worker_control = WorkerControl();
                    // Suppression belongs only to this trial clone, never to its source.
                    suppressed = true;
                    std::unique_ptr<Space> root;
                    try {
                        root.reset(trial(home));
                    } catch (...) {
                        suppressed = false;
                        throw;
                    }
                    suppressed = false;
                    pending->engine = std::make_unique<DFS<Space>>(root.get(), o);
                    (void)root.release();
                }
                std::unique_ptr<Space> solution(pending->engine->next());
                pending->publish();
                if (solution)
                    result = Result::Found;
                else if (pending->engine->end_reason() != EndReason::Limit)
                    result = Result::Exhausted;
                pending->caller = nullptr;
                pending->options = nullptr;
            } catch (...) {
                pending->publish();
                pending->caller = nullptr;
                pending->options = nullptr;
                throw;
            }
            if (result == Result::Unset)
                return false;
            delete pending;
            pending = nullptr;
            return true;
        }
        const Choice*
        choice(Space& home) override {
            Statistics stat;
            Options options;
            (void)prepare(home, stat, options);
            return new CompletionChoice(*this, result == Result::Exhausted, revision);
        }
        const Choice*
        choice(const Space&, Archive& e) override {
            bool fail;
            unsigned int high, low;
            e >> fail >> high >> low;
            return new CompletionChoice(*this, fail, (static_cast<unsigned long long>(high) << 32) | low);
        }
        ExecStatus
        commit(Space&, const Choice& c, unsigned int) override {
            const CompletionChoice& ch = down_cast<const CompletionChoice&>(c);
            if (ch.fail)
                return ES_FAILED;
            // A strengthened replay must return to preparation before being solved.
            if (revision == ch.revision) {
                done = true;
                result = Result::Found;
            }
            return ES_OK;
        }
        size_t
        dispose(Space& home) override {
            home.ignore(*this, AP_DISPOSE, false);
            delete pending;
            pending = nullptr;
            (void)Brancher::dispose(home);
            return sizeof(*this);
        }
    };
} // namespace Gecode::Search

#endif

// STATISTICS: search-other
