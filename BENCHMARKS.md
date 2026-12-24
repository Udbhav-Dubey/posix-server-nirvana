# Benchmarks

Benchmarks for posix-server-nirvana: how it compares to nginx, the `listen()` backlog bug found by benchmarking, and poll() vs the old thread-per-connection version.

## Setup

- CPU: Ryzen 5 5500U, Linux (Manjaro), release build
- Tool: ApacheBench 2.3 (`ab`), `-n 50000` unless noted
- Target: `/` on the server, one static HTML file of **11,307 bytes**
- Everything runs over loopback (`127.0.0.1`), and `ab` shares the CPU with the server
- Server stdout redirected to `/dev/null` so terminal printing is not measured
- Zero failed requests in every run below

These numbers measure the server's request parse/dispatch/write path on one machine. They are not real network conditions.

## 1. The `listen()` backlog bug

The server used `listen(server_socket, 10)`. At 100 concurrent clients the accept queue overflowed and the kernel dropped connections. The dropped clients retry after a delay, so throughput looks fine but a few requests wait seconds.

Method: for each build, start a **fresh** server, run `ab -n 50000 -c 100`, and read the change in the kernel's `TcpExtListenOverflows` counter across the run. Five fresh starts per build. "Worst" is the longest request in `ab`'s Total column, and p99 is the 99% line of `ab`'s percentile table.

| Run | Backlog 10: req/s | p99 | worst | new overflows | `SOMAXCONN`: req/s | p99 | worst | new overflows |
|---|---|---|---|---|---|---|---|---|
| 1 | 21,846 | 3 ms | 1,441 ms | 218 | 22,170 | 5 ms | 7 ms | 0 |
| 2 | 21,706 | 2 ms | 1,841 ms | 268 | 21,916 | 7 ms | 7 ms | 0 |
| 3 | 21,916 | 3 ms | 1,845 ms | 239 | 21,750 | 6 ms | 9 ms | 0 |
| 4 | 20,228 | 3 ms | 1,844 ms | 281 | 21,971 | 6 ms | 8 ms | 0 |
| 5 | 20,840 | 3 ms | 1,865 ms | 317 | 22,035 | 6 ms | 7 ms | 0 |

- **The effect is tail latency, not throughput.** Median req/s is 21.7k with a backlog of 10 and 22.0k with `SOMAXCONN`. The worst request was 1.4-1.9 s with a backlog of 10 in every run, and 7-9 ms with `SOMAXCONN` in every run.
- **p99 does not show the bug.** p99 was 2-3 ms with a backlog of 10 and 5-7 ms with `SOMAXCONN`. The overflowed connections are about 0.5% of the 50,000 requests (218-317 per run), which is below the 1% that p99 covers. They only appear in the worst-request time and the overflow count. The larger queue adds a few ms at p99 because connections wait in line instead of being dropped.
- **Drops are real and repeatable.** 218-317 overflowed connections per run with a backlog of 10, and none in five runs with `SOMAXCONN` (4096 on this machine, from `/proc/sys/net/core/somaxconn`).
- A single earlier run with the old backlog looked worse (about 6.5k req/s, 7.6 s worst request). It did not repeat in later fresh-start runs (an earlier set of five runs per build gave the same picture: worst request 1.2-2.7 s vs 6-7 ms, 190-288 overflows vs 0), so it is not used as a headline number.
- Once a backlog-10 server had warmed up, a second `ab` run against the same process showed no new drops. Fresh starts are what expose the bug, so the test restarts the server every time.
- The old thread-per-connection version's source also has `listen(..., 10)`. Its c=100 run in section 3 showed no multi-second stall.

## 2. Against nginx

nginx 1.30.5, `worker_processes 1`, `access_log off`, `sendfile on`, serving the same 11,307-byte file. The nirvana numbers here are from before the backlog fix, at concurrency levels where it did not matter much.

| Concurrency | nirvana (req/s) | nginx (req/s) |
|---|---|---|
| c=10 | 21,941 | 20,835 |
| c=20 | 21,189 | 21,606 |

Within a few percent of nginx on a small static file. Single runs on loopback have a few percent of noise, so this is "about the same", not "faster than nginx". nginx also sends ~149 more bytes per response (extra headers).

Logging cost: an earlier run with per-request printing enabled did 19,276 req/s at c=10 vs 21,941 silent (about 14% lower). That comparison used 10k vs 50k requests, so treat it as rough.

## 3. poll() vs thread-per-connection

The old version spawns a detached `std::thread` per connection (one `recv`, one `send`, close). The current version uses a single thread with `poll()`.

Memory with 500 idle connections (`ps -o rss=,vsz=,nlwp=`):

| | Threads | RSS | VSZ (reserved address space) |
|---|---|---|---|
| poll, idle | 1 | 4,380 KB | 7,468 KB |
| poll, 500 connections | 1 | 4,420 KB | 7,468 KB |
| threaded, idle | 1 | 4,380 KB | 7,464 KB |
| threaded, 500 connections | 501 | 10,756 KB | 4,105,596 KB (~3.9 GB) |

Threaded costs ~13 KB of real RAM and ~8.2 MB of reserved address space per connection (default 8 MB thread stack). Linux commits stack pages lazily, so RSS looks cheap. The real limits at 10,000+ connections are thread count, ulimits and overcommit.

Throughput and latency:

| | poll | threaded |
|---|---|---|
| c=20 requests/sec | 21,697 | 19,913 |
| c=20 worst request | 3 ms | 6 ms |
| c=100 requests/sec | 21,665 | 17,810 |
| c=100 p99 | 6 ms | 8 ms |
| c=100 worst request | 7 ms | 13 ms |

poll is about 9% faster at c=20 and about 22% faster at c=100, and stays flat as concurrency rises. Poll and threaded numbers come from separate runs, so differences of a few percent are noise. The c=100 gap is large enough to hold.

The threaded version also logs every request under a mutex, so part of its gap is logging cost, not only threading.

## Reproduce

```bash
# build
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

# run silent
./build/nirvana > /dev/null 2>&1 &

# benchmark
ab -n 50000 -c 10  http://127.0.0.1:28333/
ab -n 50000 -c 20  http://127.0.0.1:28333/
ab -n 50000 -c 100 http://127.0.0.1:28333/

# did the kernel drop connections?
nstat -az TcpExtListenOverflows TcpExtListenDrops
```

For the backlog test, restart the server before every run (a warmed-up server can hide the drops):

```bash
for i in 1 2 3 4 5; do
  pkill nirvana; sleep 2
  ./build/nirvana > /dev/null 2>&1 &
  sleep 1
  o1=$(nstat -az TcpExtListenOverflows | awk '/Overflows/{print $2}')
  ab -n 50000 -c 100 http://127.0.0.1:28333/ 2>/dev/null | awk '/Requests per second/{r=$4} /^ +99%/{p=$2} /Total:/{m=$NF} END{printf "req/s %s  p99 %s ms  worst %s ms  ", r, p, m}'
  o2=$(nstat -az TcpExtListenOverflows | awk '/Overflows/{print $2}')
  echo "new overflows: $((o2-o1))"
done
pkill nirvana
```

Run one server at a time (both versions use port 28333).

## Caveats

- Loopback on one machine, `ab` sharing the CPU, one small static file.
- Results from separate runs differ by a few percent.
- `nstat` counters are cumulative since boot, so the backlog test reports the change per run.
- The backlog test is five runs per build. It shows a clear gap, but it is a small sample on one machine.
- epoll is not implemented yet, so there are no epoll numbers.
