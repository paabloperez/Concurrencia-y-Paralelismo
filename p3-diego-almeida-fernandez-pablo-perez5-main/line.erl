-module(line).

-export([start/1, send/2, stop/1]).

% Inicia la línea de procesos
start(N) ->
    Pid = spawn(fun() -> process_loop(0, create_processes(N - 1, self(), undefined)) end),
    Pid.

% Crea la línea de procesos en secuencia
create_processes(0, Next, _) -> Next;
create_processes(N, Next, Prev) ->
    Pid = spawn(fun() -> process_loop(N, Next) end),
    create_processes(N - 1, Pid, Next).

% Loop de cada proceso
process_loop(Id, Next) ->
    receive
        {message, Msg} ->
            io:format("~p mensaje recibido ~p~n", [Id, Msg]),
            case Next of
                undefined -> ok;
                _ -> Next ! {message, Msg}
            end,
            process_loop(Id, Next);
        stop ->
            case Next of
                undefined -> ok;  % El último proceso se detiene
                _ -> Next ! stop  % Propaga stop al siguiente
            end
    end.

% Enviar un mensaje al primer proceso
send(Pid, Msg) ->
    Pid ! {message, Msg},
    ok.

% Detener toda la línea de procesos
stop(Pid) ->
    Pid ! stop.

