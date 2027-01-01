# syntax=docker/dockerfile:1

# Build the web player into static files.
FROM node:24-alpine AS build
WORKDIR /app

# Dependencies first, so this layer survives source edits.
COPY package.json package-lock.json ./
RUN npm ci

COPY tsconfig.json ./
COPY web ./web
# The type check in `npm run build` reaches into tools/release.
COPY tools ./tools
# vite.config.ts serves data/ as publicDir, and copies it into the build.
COPY data ./data
RUN npm run build

# Serve the build with nginx.
FROM nginx:1.29-alpine AS serve
COPY docker/nginx.conf /etc/nginx/conf.d/default.conf
COPY --from=build /app/web/dist /usr/share/nginx/html
EXPOSE 80
