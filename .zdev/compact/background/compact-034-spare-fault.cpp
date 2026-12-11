#include <gecode/int.hh>
#include <cstdio>
using namespace Gecode;

struct S : Space {
  IntVar x;
  S(void) : x(*this,IntSet({0,1,2,3,5,6,7})) {}
  S(S& s) : Space(s) { x.update(*this,s.x); }
  Space* copy(void) override { return new S(*this); }
};

static unsigned int ranges(const IntVar& x) {
  unsigned int n=0; for (IntVarRanges i(x); i(); ++i) n++; return n;
}

int main(void) {
  namespace FailPoint = Gecode::Support::FailPoint;
  S source;
  S* clone=static_cast<S*>(source.clone());
  Int::IntView v(clone->x);

  // Two live pairs clone into capacity three.  The first split is covered by
  // headroom, so an armed allocation fail point must remain untouched.
  FailPoint::fail_after(FailPoint::Phase::IntVarPairBuffer,0);
  try {
    ModEvent me=v.nq(*clone,1);
    if ((me == Int::ME_INT_FAILED) || clone->failed() || clone->x.in(1) ||
        (ranges(clone->x) != 3)) return 1;
  } catch (...) { FailPoint::reset(); return 2; }
  if (FailPoint::count() != 0) { FailPoint::reset(); return 3; }
  FailPoint::reset();

  // Splitting another non-singleton needs four pairs and therefore growth.
  // The injected failure must leave the three-pair domain intact.
  FailPoint::fail_after(FailPoint::Phase::IntVarPairBuffer,0);
  try { (void) v.nq(*clone,6); FailPoint::reset(); return 4; }
  catch (const MemoryExhausted&) { FailPoint::reset(); }
  catch (...) { FailPoint::reset(); return 5; }
  if (!clone->x.in(6) || clone->x.in(1) || (ranges(clone->x) != 3)) return 6;

  ModEvent me=v.nq(*clone,6);
  bool ok=(me != Int::ME_INT_FAILED) && !clone->failed() && !clone->x.in(6) &&
          !clone->x.in(1) && (ranges(clone->x) == 4) && source.x.in(1) &&
          source.x.in(6);
  std::printf("headroom_split=allocation_free growth_failure=recovered ranges=%u\n",
              ranges(clone->x));
  delete clone;
  return ok ? 0 : 7;
}
