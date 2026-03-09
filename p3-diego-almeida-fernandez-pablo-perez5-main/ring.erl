-module(ring).

-export([start/1, send/3, stop/1]).

% Inicia el anillo de procesos
start(N) ->
    Pid = spawn(fun() -> process_loop(0, create_ring(N - 1, self(), self())) end),
    Pid.

% Crea un anillo de procesos donde el último apunta al primero
create_ring(0, First, Prev) -> 
    Prev ! {set_next, First},  % El último proceso apunta al primero
    First;
create_ring(N, First, Prev) ->
    Pid = spawn(fun() -> process_loop(N, undefined) end),
    Prev ! {set_next, Pid},    % Enlazamos el proceso anterior con el nuevo
    create_ring(N - 1, First, Pid).

% Loop de cada proceso
process_loop(Id, Next) ->
    receive
        {set_next, Pid} -> 
            process_loop(Id, Pid);  % Configura el siguiente proceso

        {message, 0, Msg} ->
            io:format("~p recibido mensaje ~p con 0 restantes~n", [Id, Msg]);

        {message, Count, Msg} ->
            io:format("~p recibido mensaje ~p con ~p restantes~n", [Id, Msg, Count]),
            Next ! {message, Count - 1, Msg},
            process_loop(Id, Next);

        stop ->
            io:format("~p terminando~n", [Id]),
            case Next of
                undefined -> ok;
                _ -> Next ! stop  % Propaga stop en el anillo
            end
    end.

% Enviar mensaje al anillo
send(Pid, N, Msg) ->
    Pid ! {message, N, Msg},
    ok.

% Detener el anillo
stop(Pid) ->
    Pid ! stop.

