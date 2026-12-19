% FAMILY.PRO - Tiny Prolog sample
parent(tom, bob).
parent(tom, liz).
parent(bob, ann).
parent(bob, pat).
parent(pat, jim).

grandparent(X, Z) :-
    parent(X, Y), parent(Y, Z).

ancestor(X, Z) :- parent(X, Z).
ancestor(X, Z) :-
    parent(X, Y), ancestor(Y, Z).

:- writeln('grandchildren of tom:').
:- forall(grandparent(tom, W), writeln(W)).
:- writeln('ancestors of jim:').
:- forall(ancestor(A, jim), writeln(A)).
:- findall(X, parent(tom, X), Kids),
   write('children of tom: '), writeln(Kids).
