%
%  Main authors:
%     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
%
%  Copyright:
%     Mikael Zayenz Lagerkvist, 2026
%
%  This file is part of Gecode, the generic constraint
%  development environment:
%     http://www.gecode.dev
%
%  Permission is hereby granted, free of charge, to any person obtaining
%  a copy of this software and associated documentation files (the
%  "Software"), to deal in the Software without restriction, including
%  without limitation the rights to use, copy, modify, merge, publish,
%  distribute, sublicense, and/or sell copies of the Software, and to
%  permit persons to whom the Software is furnished to do so, subject to
%  the following conditions:
%
%  The above copyright notice and this permission notice shall be
%  included in all copies or substantial portions of the Software.
%
%  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
%  EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
%  MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
%  NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
%  LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
%  OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
%  WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
%
%

include "fzn_regular.mzn";

% Reified regular as one regular constraint over an extended automaton. Values
% outside 1..S read as the symbol S + 1, which leads to a dead state. A final
% symbol encodes b: from an accepting state only S + 3 (true) reaches the end
% state, and from any other state only S + 2 (false) does.
predicate fzn_regular_reif(array[int] of var int: xs, int: Q, int: S,
                           array[int,int] of int: d, int: q0, set of int: F,
                           var bool: b) =
  if length(xs) = 0 then
    b = (q0 in F)
  else
    let {
      int: other = S + 1;
      int: dead = Q + 1;
      int: done = Q + 2;
      array[1..Q+2, 1..S+3] of int: dd = array2d(1..Q+2, 1..S+3, [
        if r <= Q /\ c <= S then
          if d[r,c] = 0 then dead else d[r,c] endif
        elseif c <= other then
          if r <= dead then dead else 0 endif
        elseif r = done then
          0
        elseif (c = S + 3) = (r in F) then
          done
        else
          0
        endif
      | r in 1..Q+2, c in 1..S+3]);
      array[int] of var 1..other: ys = [gecode_regular_symbol(x, S) | x in xs];
    } in
      gecode_regular(ys ++ [S + 2 + bool2int(b)], Q + 2, S + 3, array1d(dd), q0, {done})
  endif;

% The symbol of x in fzn_regular_reif: x itself in 1..S, otherwise S + 1.
% Small domains map through an element constraint, which keeps propagation
% domain consistent.
function var int: gecode_regular_symbol(var int: x, int: S) =
  if dom(x) subset 1..S then
    x
  elseif has_bounds(x) /\ ub(x) - lb(x) < 1024 then
    array1d(lb(x)..ub(x), [if v in 1..S then v else S + 1 endif | v in lb(x)..ub(x)])[x]
  else
    if x in 1..S then x else S + 1 endif
  endif;
