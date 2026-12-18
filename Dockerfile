FROM ubuntu:24.04 AS build
RUN apt-get update && apt-get install -y --no-install-recommends g++ make \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN g++ -O2 -std=c++20 -pthread bench.cpp -o bench \
 && g++ -O2 -std=c++20 -pthread server.cpp -o server \
 && g++ -O2 -std=c++20 loadgen.cpp -o loadgen

FROM ubuntu:24.04
WORKDIR /app
COPY --from=build /src/bench /src/server /src/loadgen /app/
CMD ["./bench", "100000"]