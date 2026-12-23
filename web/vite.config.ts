import { defineConfig } from 'vitest/config'

export default defineConfig({
  // The data folder is served as it is, and copied into the build.
  publicDir: '../data',
  build: { chunkSizeWarningLimit: 800 },
  test: { testTimeout: 30_000 },
})
