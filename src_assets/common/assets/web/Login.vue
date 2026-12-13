<template>
  <Navbar-Simple></Navbar-Simple>
  <main id="content" class="container py-5" role="main">
    <div class="row justify-content-center">
      <div class="col-sm-10 col-md-7 col-lg-5 col-xl-4">
        <div class="card login-card shadow-sm">
          <div class="card-body p-4">
            <div class="text-center mb-4">
              <div class="login-icon mx-auto mb-3" aria-hidden="true">
                <lock :size="26"></lock>
              </div>
              <h1 class="h4 mb-1">{{ $t('login.title') }}</h1>
              <p class="text-muted small mb-0">{{ $t('login.subtitle') }}</p>
            </div>

            <div class="alert alert-success py-2 small" v-if="loggedOut && !error" role="status">
              {{ $t('login.logged_out') }}
            </div>

            <form method="post" action="/api/login" @submit.prevent="submit" novalidate>
              <div class="mb-3">
                <label for="loginUsername" class="form-label">{{ $t('_common.username') }}</label>
                <input type="text" class="form-control" id="loginUsername" name="username"
                  autocomplete="username" autocapitalize="none" spellcheck="false" required
                  v-model="username" :disabled="loading" ref="username" />
              </div>
              <div class="mb-3">
                <label for="loginPassword" class="form-label">{{ $t('_common.password') }}</label>
                <div class="input-group">
                  <input :type="showPassword ? 'text' : 'password'" class="form-control" id="loginPassword"
                    name="password" autocomplete="current-password" required
                    v-model="password" :disabled="loading" ref="password" />
                  <button type="button" class="btn btn-outline-secondary" @click="showPassword = !showPassword"
                    :title="showPassword ? $t('login.hide_password') : $t('login.show_password')"
                    :aria-label="showPassword ? $t('login.hide_password') : $t('login.show_password')">
                    <eye-off v-if="showPassword" :size="18"></eye-off>
                    <eye v-else :size="18"></eye>
                  </button>
                </div>
              </div>
              <div class="form-check mb-1">
                <input class="form-check-input" type="checkbox" id="loginRemember" name="remember"
                  v-model="remember" :disabled="loading" />
                <label class="form-check-label" for="loginRemember">{{ $t('login.remember') }}</label>
              </div>
              <p class="form-text mt-0 mb-3">{{ $t('login.remember_desc') }}</p>

              <button type="submit" class="btn btn-primary w-100" :disabled="loading || lockedSeconds > 0">
                <span v-if="loading" class="spinner-border spinner-border-sm me-1" aria-hidden="true"></span>
                <log-in v-else :size="18" class="icon"></log-in>
                {{ $t('login.submit') }}
              </button>

              <div class="alert alert-danger mt-3 mb-0 py-2 small" v-if="error" role="alert">
                {{ error }}
              </div>
            </form>
          </div>
        </div>
      </div>
    </div>
  </main>
</template>

<script>
  import { Eye, EyeOff, Lock, LogIn } from '@lucide/vue'
  import NavbarSimple from './NavbarSimple.vue'

  /**
   * @brief Local storage key of the last username used with "remember me".
   */
  export const REMEMBERED_USERNAME_KEY = 'aurora_remembered_username'

  /**
   * @brief Accept only same-site paths as redirect targets after login.
   *
   * Absolute URLs, protocol-relative URLs (`//host`) and backslash tricks are rejected so the
   * login page cannot be abused to send users to another site.
   *
   * @param {string|null} target Requested redirect target.
   * @return {string} A safe path, `/` if the target is not acceptable.
   */
  export function safeRedirect(target) {
    if (typeof target !== 'string' || !target.startsWith('/') || target.startsWith('//') || target.includes('\\')) {
      return '/'
    }
    if (target === '/login' || target.startsWith('/login?') || target.startsWith('/login/')) {
      return '/'
    }
    return target
  }

  /**
   * @brief Read a value from local storage without failing when storage is unavailable.
   *
   * @param {string} key Storage key.
   * @return {string|null} The stored value.
   */
  function readStorage(key) {
    try {
      return globalThis.localStorage?.getItem(key) ?? null
    } catch {
      return null
    }
  }

  /**
   * @brief Write or remove a value in local storage without failing when storage is unavailable.
   *
   * @param {string} key Storage key.
   * @param {string|null} value Value to store, `null` removes the key.
   */
  function writeStorage(key, value) {
    try {
      if (value === null) {
        globalThis.localStorage?.removeItem(key)
      } else {
        globalThis.localStorage?.setItem(key, value)
      }
    } catch {
      // Storage may be disabled; remembering the username is only a convenience.
    }
  }

  export default {
    components: {
      Eye,
      EyeOff,
      Lock,
      LogIn,
      NavbarSimple,
    },
    data() {
      const params = new URLSearchParams(globalThis.location?.search ?? '')
      const rememberedUsername = readStorage(REMEMBERED_USERNAME_KEY)
      return {
        username: rememberedUsername ?? '',
        password: '',
        remember: rememberedUsername !== null,
        showPassword: false,
        loading: false,
        error: null,
        lockedSeconds: 0,
        lockTimer: null,
        loggedOut: params.get('logged_out') === '1',
        redirect: safeRedirect(params.get('redirect')),
      }
    },
    mounted() {
      // Focus the first empty field so the user can start typing right away.
      const field = this.username ? this.$refs.password : this.$refs.username
      field?.focus()
    },
    beforeUnmount() {
      clearInterval(this.lockTimer)
    },
    methods: {
      /**
       * @brief Send the credentials and continue to the requested page on success.
       *
       * @return {Promise<void>} Completion of the login request.
       */
      async submit() {
        if (this.loading || this.lockedSeconds > 0) {
          return
        }
        if (!this.username || !this.password) {
          this.error = this.$t('login.missing_fields')
          return
        }

        this.error = null
        this.loading = true
        let response
        try {
          response = await fetch('/api/login', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            credentials: 'same-origin',
            body: JSON.stringify({ username: this.username, password: this.password, remember: this.remember }),
          })
        } catch {
          this.loading = false
          this.error = this.$t('login.network_error')
          return
        }

        if (response.status === 200) {
          writeStorage(REMEMBERED_USERNAME_KEY, this.remember ? this.username : null)
          globalThis.location.replace(this.redirect)
          return
        }

        this.loading = false
        this.password = ''
        if (response.status === 401) {
          this.error = this.$t('login.invalid_credentials')
        } else if (response.status === 429) {
          let seconds = Number.parseInt(response.headers?.get?.('Retry-After') ?? '', 10)
          if (!Number.isFinite(seconds) || seconds <= 0) {
            seconds = 60
          }
          this.startLockout(seconds)
        } else {
          this.error = this.$t('login.server_error')
        }
      },

      /**
       * @brief Disable the form and show a countdown until logging in is allowed again.
       *
       * @param {number} seconds Lockout duration in seconds.
       */
      startLockout(seconds) {
        clearInterval(this.lockTimer)
        this.lockedSeconds = seconds
        this.error = this.$t('login.locked', { minutes: Math.ceil(seconds / 60) })
        this.lockTimer = setInterval(() => {
          this.lockedSeconds -= 1
          if (this.lockedSeconds <= 0) {
            clearInterval(this.lockTimer)
            this.lockTimer = null
            this.lockedSeconds = 0
            this.error = null
          } else {
            this.error = this.$t('login.locked', { minutes: Math.ceil(this.lockedSeconds / 60) })
          }
        }, 1000)
      },
    },
  }
</script>

<style scoped>
  .login-card {
    border-radius: 1rem;
  }

  .login-icon {
    width: 56px;
    height: 56px;
    border-radius: 50%;
    display: flex;
    align-items: center;
    justify-content: center;
    color: var(--bs-primary);
    background: rgba(var(--bs-primary-rgb), 0.12);
  }
</style>
