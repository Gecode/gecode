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

namespace Gecode::Search {

    forceinline
    Builder::Builder(const Options& opt0, bool b0)
        : opt(opt0.expand()), b(b0) {}
    forceinline Options&
    Builder::options() {
        return opt;
    }
    forceinline const Options&
    Builder::options() const {
        return opt;
    }
    forceinline bool
    Builder::best() const {
        return b;
    }

    /**
     * \brief Return \a s as the space type \a T of a builder
     *
     * Throws WrongSpaceType for a space of another type, before an engine
     * takes ownership of \a s.
     */
    template <class T>
    forceinline T*
    build_space(Space* s) {
        T* t = dynamic_cast<T*>(s);
        if ((s != nullptr) && (t == nullptr))
            throw WrongSpaceType("Search::build");
        return t;
    }

    template <class T, class E>
    forceinline Engine*
    build(Space* s, const Options& opt) {
        E engine(build_space<T>(s), opt);
        Base<T>* eb = &engine;
        Engine* e = eb->e;
        eb->e = nullptr;
        return e;
    }

    template <class T, template <class> class E>
    forceinline Engine*
    build(Space* s, const Options& opt) {
        E<T> engine(build_space<T>(s), opt);
        Base<T>* eb = &engine;
        Engine* e = eb->e;
        eb->e = nullptr;
        return e;
    }

} // namespace Gecode::Search

// STATISTICS: search-other
