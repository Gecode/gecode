/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2008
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
 *
 */

#include <ctime>

namespace Gecode {

    /**
     * \brief Value-type random number generator
     *
     * Copying preserves the full state in independent storage, and split()
     * derives an independent stream:
     * \code
     * Rnd parent(42);
     * Rnd same = parent;
     * Rnd child = parent.split(1);
     * \endcode
     *
     * Branchers key each selector's copy by brancher id and selector role,
     * draw from a copy of the state, and replace it by its split for the
     * committed alternative on commit. The state at any node is therefore
     * determined by the posted state and path, and reproduced by cloning and
     * recomputation (excluding nondeterminism from parallel scheduling or
     * weakly monotonic propagation). Meta engines split brancher selectors per
     * spoke via Space::random_split().
     *
     * Generators owned by a model are copied with the space; split them with
     * split(const MetaContext&) in Space::spoke() so spokes draw independent
     * streams, and make custom brancher state a function of the path. Rnd uses
     * Support::SplitMix; any engine satisfying Support::Random can be used
     * with RndGenerator<Engine>.
     *
     * \ingroup TaskModel
     */
    template <class Engine>
    class RndGenerator {
        Support::Random<Engine> r;

    public:
        /// Generator seeded with 1
        RndGenerator() : r(1) {}
        /// Seed explicitly, so an integer never converts to a generator
        explicit RndGenerator(uint64_t seed) : r(seed) {}
        /// Use the state of \a source
        explicit RndGenerator(const Support::Random<Engine>& source) : r(source) {}
        /// Return a generator for alternative \a a, leaving this one unchanged
        RndGenerator
        split(uint32_t a) const {
            return RndGenerator(r.split(a));
        }
        /**
         * \brief Return a generator split for the spoke of \a c
         *
         * Matches Space::random_split() for brancher selectors; use this on
         * model-owned generators in Space::spoke() so spokes draw differently.
         */
        RndGenerator
        split(const MetaContext& c) const {
            const bool restart = c.engine() == MetaEngine::Restart;
            const uint64_t i = restart ? c.episode() : c.asset();
            return split(restart ? UINT32_MAX : UINT32_MAX - 1)
                .split(static_cast<uint32_t>(i >> 32))
                .split(static_cast<uint32_t>(i));
        }
        void
        seed(uint64_t value) {
            r.seed(value);
        }
        void
        time() {
            seed(static_cast<uint64_t>(::time(nullptr)));
        }
        void
        hw() {
            seed((static_cast<uint64_t>(Support::hwrnd()) << 32) | Support::hwrnd());
        }
        std::string
        state() const {
            return r.state_string();
        }
        void
        state(const std::string& text) {
            r.state(text);
        }
        static const char*
        name() {
            return Engine::name();
        }
        template <class Type>
        Type
        operator()(Type bound) {
            return r(bound);
        }
    };

    /// Default generator, using the SplitMix engine
    using Rnd = RndGenerator<Support::SplitMix>;

} // namespace Gecode

// STATISTICS: kernel-other
