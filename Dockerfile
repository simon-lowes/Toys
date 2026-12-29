# Builds the C++20 WebAssembly DSP engine and serves the TOYS Web Studio with nginx.
# Dokploy: Settings > Build > Builder "Dockerfile" (container port 80).
# scripts/check-container.sh tests the running container; CI runs it on every pull request.
FROM emscripten/emsdk:4.0.23 AS wasm-build
WORKDIR /src
COPY dsp ./dsp
COPY wasm ./wasm
COPY scripts/build-wasm.sh ./scripts/build-wasm.sh
RUN bash scripts/build-wasm.sh

FROM nginx:1.31-alpine
COPY deploy/nginx.conf /etc/nginx/conf.d/default.conf
RUN rm -rf /usr/share/nginx/html/*
COPY web/index.html /usr/share/nginx/html/index.html
COPY web/styles /usr/share/nginx/html/styles
COPY web/assets /usr/share/nginx/html/assets
COPY web/src /usr/share/nginx/html/src
COPY web/beta /usr/share/nginx/html/b/t9k4m
RUN mkdir -p /usr/share/nginx/html/b/t9k4m/files
COPY --from=wasm-build /src/web/src/wasm/toys_dsp.js /usr/share/nginx/html/src/wasm/toys_dsp.js
COPY --from=wasm-build /src/web/src/wasm/toys_dsp.wasm /usr/share/nginx/html/src/wasm/toys_dsp.wasm
COPY LICENSE THIRD_PARTY_NOTICES.txt /usr/share/nginx/html/
EXPOSE 80
