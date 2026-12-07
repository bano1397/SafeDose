import { defineConfig } from 'vite';
import react from '@vitejs/plugin-react';

// Dev server stays on loopback; /api goes to the local bridge (which enforces Origin checks).
export default defineConfig({
  plugins: [react()],
  server: {
    host: '127.0.0.1',
    port: 5173,
    strictPort: true,
    proxy: { '/api': { target: 'http://127.0.0.1:8787', changeOrigin: false } },
  },
});
