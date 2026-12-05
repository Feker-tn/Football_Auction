FROM ubuntu:24.04 AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY football_web.cpp .
RUN g++ -std=c++17 -O2 -Wall -Wextra -o /football_web football_web.cpp

FROM ubuntu:24.04
COPY --from=build /football_web /football_web
RUN apt-get update && apt-get install -y --no-install-recommends \
    libstdc++6 \
    && rm -rf /var/lib/apt/lists/*
ENV PORT=8080
EXPOSE 8080
CMD ["/football_web"]