import { createApp } from 'vue'

import App from './App.vue'
import { installSessionGuard } from './fetch_utils'
import { initApp } from './init'
import router from './router'
import { loadAutoTheme } from './theme'

loadAutoTheme()
installSessionGuard()

const app = createApp(App)
app.use(router)
initApp(app)
