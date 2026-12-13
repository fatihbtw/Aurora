import { notifyKey } from './Notification.vue'

/**
 * The set of error messages that indicate a CSRF validation failure.
 */
const CSRF_ERRORS = new Set(['Missing CSRF token', 'Invalid CSRF token', 'CSRF token expired'])

/**
 * Wrapper around the native fetch that automatically detects CSRF errors
 * (HTTP 400 with a known CSRF error message) and displays a notification.
 *
 * @param {string} url - The URL to fetch.
 * @param {RequestInit} [options] - Standard fetch options.
 * @returns {Promise<Response>} The fetch Response.
 */
export async function apiFetch(url, options) {
  const response = await fetch(url, options)

  if (response.status === 400) {
    let body = null
    try {
      body = await response.clone().json()
    } catch (e) {
      console.debug('apiFetch: response body is not JSON', e)
    }

    if (body && CSRF_ERRORS.has(body.error)) {
      notifyKey.error('_common.csrf_error_desc', '_common.csrf_error')
    }
  }

  return response
}

/**
 * @brief Check whether a request targets an API endpoint of this Web UI that needs a login.
 *
 * @param {RequestInfo|URL} input The fetch input.
 * @param {Location} location The current page location.
 * @return {boolean} True for same-origin `/api/` requests other than the login itself.
 */
export function isProtectedApiRequest(input, location) {
  let url
  try {
    url = new URL(input instanceof Request ? input.url : String(input), location.href)
  } catch {
    return false
  }
  return url.origin === location.origin && url.pathname.startsWith('/api/') && url.pathname !== '/api/login'
}

/**
 * @brief Build the login page URL that returns to the current page afterwards.
 *
 * @param {Location} location The current page location.
 * @return {string} Login page path with a redirect parameter.
 */
export function loginUrl(location) {
  const current = location.pathname + location.search + location.hash
  return '/login?redirect=' + encodeURIComponent(current)
}

/**
 * @brief Send the browser to the login page whenever an API request reports an expired session.
 *
 * Wraps the global fetch once, so every page benefits without changing each call site.
 *
 * @param {typeof globalThis} [scope] Global object holding fetch and location.
 */
export function installSessionGuard(scope = globalThis) {
  const originalFetch = scope.fetch
  if (typeof originalFetch !== 'function' || originalFetch.sessionGuard) {
    return
  }

  const guardedFetch = async (input, init) => {
    const response = await originalFetch(input, init)
    if (response.status === 401 && isProtectedApiRequest(input, scope.location) && scope.location.pathname !== '/login') {
      scope.location.replace(loginUrl(scope.location))
    }
    return response
  }
  guardedFetch.sessionGuard = true
  scope.fetch = guardedFetch
}

/**
 * @brief End the session on the server and open the login page.
 *
 * @param {typeof globalThis} [scope] Global object holding fetch and location.
 * @return {Promise<void>} Completion of the logout request.
 */
export async function logout(scope = globalThis) {
  try {
    await scope.fetch('/api/logout', { method: 'POST', credentials: 'same-origin' })
  } catch (e) {
    console.debug('logout: request failed', e)
  }
  scope.location.replace('/login?logged_out=1')
}
