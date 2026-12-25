-module(hello).
-export([main/0]).
fib(0) -> 0;
fib(1) -> 1;
fib(N) when N > 1 -> fib(N - 1) + fib(N - 2).
ping(0, Parent) -> Parent ! done;
ping(N, Parent) ->
    receive
        {ping, From} ->
            From ! {pong, N},
            ping(N - 1, Parent)
    end.
main() ->
    io:format("hello from Tiny Erlang~n"),
    io:format("fib(10)=~p~n", [fib(10)]),
    L = lists:map(fun(X) -> X * X end,
                  lists:seq(1, 5)),
    io:format("squares=~p sum=~p~n",
              [L, lists:sum(L)]),
    Self = self(),
    Pid = spawn(fun() -> ping(3, Self) end),
    Pid ! {ping, Self},
    receive {pong, N1} ->
        io:format("pong ~p~n", [N1]) end,
    Pid ! {ping, Self},
    receive {pong, N2} ->
        io:format("pong ~p~n", [N2]) end,
    Pid ! {ping, Self},
    receive {pong, N3} ->
        io:format("pong ~p~n", [N3]) end,
    receive done -> io:format("done~n")
    after 1000 -> io:format("timeout~n")
    end.
