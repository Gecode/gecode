/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2005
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

#include "test/set.hh"

using namespace Gecode;

/// %Tests for sequence constraints
namespace Test::Set::Sequence {

    /**
     * \defgroup TaskTestSetSequence Sequence constraints
     * \ingroup TaskTestSet
     */
    //@{

    static IntSet ds_33(-1, 2);

    /// %Test for sequence constraint
    class Sequence : public SetTest {
    public:
        /// Create and register test
        Sequence(const char* t) : SetTest(t, 4, ds_33, false) {}
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment& x) const override {
            int max = Gecode::Set::Limits::min - 1;
            for (int i = 0; i < 4; i++) {
                CountableSetRanges xir(x.lub, x[i]);
                IntSet xi(xir);
                if (xi.ranges() > 0) {
                    int old_max = max;
                    max = xi.max();
                    if (xi.min() <= old_max)
                        return false;
                }
            }
            return true;
        }
        /// Post constraint on \a x
        void
        post(Space& home, SetVarArray& x, IntVarArray&) override {
            Gecode::sequence(home, x);
        }
    };
    Sequence _sequence("Sequence::Sequence");

    /// %Test for sequential-union constraint
    class SeqU : public SetTest {
    private:
        int n;

    public:
        /// Create and register test
        SeqU(int n0)
            : SetTest(n0 == 1 ? TestTags::check() : TestTags(TestTags::standard()), "Sequence::SeqU" + str(n0), n0 + 1,
                      ds_33, false),
              n(n0) {}
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment& x) const override {
            int max = Gecode::Set::Limits::min - 1;
            for (int i = 0; i < n; i++) {
                CountableSetRanges xir(x.lub, x[i]);
                IntSet xi(xir);
                if (xi.ranges() > 0) {
                    int old_max = max;
                    max = xi.max();
                    if (xi.min() <= old_max)
                        return false;
                }
            }
            CountableSetRanges* isrs = new CountableSetRanges[n];
            for (int i = n; i--;)
                isrs[i].init(x.lub, x[i]);
            bool ret;
            {
                Region r;
                Iter::Ranges::NaryUnion u(r, isrs, n);
                CountableSetRanges xnr(x.lub, x[n]);
                ret = Iter::Ranges::equal(u, xnr);
            }
            delete[] isrs;
            return ret;
        }
        /// Post constraint on \a x
        void
        post(Space& home, SetVarArray& x, IntVarArray&) override {
            SetVarArgs xs(x.size() - 1);
            for (int i = x.size() - 1; i--;)
                xs[i] = x[i];
            Gecode::sequence(home, xs, x[x.size() - 1]);
        }
    };
    SeqU _sequ0(0);
    SeqU _sequ1(1);
    SeqU _sequ3(3);

    /// %Test for sequence constraint where a set occurs twice, which must be empty
    class SequenceShared : public SetTest {
    public:
        /// Create and register test
        SequenceShared() : SetTest("Sequence::Shared", 2, ds_33, false) {}
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment& x) const override {
            CountableSetRanges x0(x.lub, x[0]);
            return !x0();
        }
        /// Post constraint on \a x
        void
        post(Space& home, SetVarArray& x, IntVarArray&) override {
            Gecode::sequence(home, SetVarArgs({x[0], x[1], x[0]}));
        }
    };
    SequenceShared _sequence_shared;

    /// %Test for sequential-union constraint where sets occur several times
    class SeqUShared : public SetTest {
    private:
        /// How often the union occurs in the sequence
        int n;

    public:
        /// Create and register test
        SeqUShared(int n0) : SetTest("Sequence::SeqU::Shared::" + str(n0), 2, ds_33, false), n(n0) {}
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment& x) const override {
            CountableSetRanges x0(x.lub, x[0]);
            CountableSetRanges x1(x.lub, x[1]);
            // The union can only be non-empty if it occurs exactly once
            return !x0() && ((n == 1) || !x1());
        }
        /// Post constraint on \a x
        void
        post(Space& home, SetVarArray& x, IntVarArray&) override {
            SetVarArgs xs({x[0], x[0], x[0]});
            for (int i = 0; i < n; i++)
                xs[i] = x[1];
            Gecode::sequence(home, xs, x[1]);
        }
    };
    SeqUShared _sequ_shared0(0);
    SeqUShared _sequ_shared1(1);
    SeqUShared _sequ_shared2(2);

    /// %Test that sequence without a union rejects an empty array
    class SeqEmpty : public Base {
    private:
        /// Space without variables
        class Fixture : public Space {
        public:
            Fixture() = default;
            // NOLINTNEXTLINE(modernize-use-equals-default)
            Fixture(Fixture& fixture) : Space(fixture) {}
            Space*
            copy() override {
                return new Fixture(*this);
            }
        };

    public:
        /// Create and register test
        SeqEmpty() : Base("Set::Sequence::Empty") {}
        /// Perform test
        bool
        run() override {
            Fixture home;
            try {
                Gecode::sequence(home, SetVarArgs());
            } catch (const Gecode::Set::TooFewArguments&) {
                return true;
            }
            return false;
        }
    };
    SeqEmpty _seq_empty;

    /// %Test that the union iterator of sequenced union keeps its last range and copies independently
    class NaryAppend : public Base {
    private:
        using Ranges = Iter::Ranges::Array;
        /// Whether \a i iterates exactly the ranges \a r with \a n elements
        static bool
        same(Iter::Ranges::NaryAppend<Ranges> i, const int r[][2], int n) {
            for (int k = 0; k < n; k++, ++i)
                if (!i() || (i.min() != r[k][0]) || (i.max() != r[k][1]))
                    return false;
            return !i();
        }

    public:
        /// Create and register test
        NaryAppend() : Base("Set::Sequence::NaryAppend") {}
        /// Perform test
        bool
        run() override {
            Ranges::Range a[] = {{1, 1}, {3, 4}};
            Ranges::Range b[] = {{5, 6}};
            Ranges::Range c[] = {{9, 9}};
            Ranges parts[] = {Ranges(a, 2), Ranges(a, 0), Ranges(b, 1), Ranges(c, 1)};
            const int expected[][2] = {{1, 1}, {3, 6}, {9, 9}};
            Iter::Ranges::NaryAppend<Ranges> u(parts, 4);
            // Advancing a copy must not advance the original
            Iter::Ranges::NaryAppend<Ranges> v(u);
            ++v;
            ++v;
            const int only_b[][2] = {{5, 6}};
            return same(u, expected, 3) && same(v, expected + 2, 1) &&
                   same(Iter::Ranges::NaryAppend<Ranges>(parts + 2, 1), only_b, 1);
        }
    };
    NaryAppend _nary_append;

} // namespace Test::Set::Sequence
// STATISTICS: test-set
