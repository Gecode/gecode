%
%  Main authors:
%     Guido Tack <tack@gecode.dev>
%
%  Copyright:
%     Guido Tack, 2007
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

% s = {i + xoff : x[i] in t} for 0-based positions i. Values above max(ub(t))
% are never in t; x and t must not hold negative values.
predicate gecode_roots(array[int] of var int: x, int: xoff,
                       var set of int: s, var set of int: t);

predicate fzn_roots(array[int] of var int: x, var set of int: s,
                    var set of int: t) =
  if length(x) > 0 /\ ub(t) != {} /\
     % Gecode's channel takes no negative values, and set elements are
     % bounded by Gecode's set limits
     lb_array(x) >= 0 /\ min(ub(t)) >= 0 /\ max(ub(t)) <= 1073741822 /\
     min(index_set(x)) >= -1073741822 /\ max(index_set(x)) <= 1073741822 /\
     % The native form makes one set per value up to max(ub(t)), where this
     % decomposition reifies each value of ub(t) for each element of x
     max(ub(t)) <= card(ub(t)) * length(x) then
      gecode_roots(x, min(index_set(x)), s, t)
  else
      % All values in 's' must map to a value in 't'.
      forall(i in ub(s)) (
          i in s -> x[i] in t
      ) /\
      % All values in 't' must be mapped from a value in 's'.
      forall(i in ub(t)) (
          i in t -> forall(j in index_set(x)) (x[j] == i -> j in s)
      )
  endif;
