import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest'

vi.mock('../../src_assets/common/assets/web/NavbarSimple.vue', () => ({
  default: { template: '<div />' },
}))

import Login, { REMEMBERED_USERNAME_KEY, safeRedirect } from '../../src_assets/common/assets/web/Login.vue'

/**
 * @brief Build a login component context like Vue would, with a stubbed translation function.
 *
 * @return {object} Component data bound to its methods.
 */
function createContext() {
  const ctx = Login.data()
  ctx.$t = (key, values) => (values ? `${key}:${JSON.stringify(values)}` : key)
  for (const [name, method] of Object.entries(Login.methods)) {
    ctx[name] = method.bind(ctx)
  }
  return ctx
}

/**
 * @brief Create a fetch response stub.
 *
 * @param {number} status HTTP status code.
 * @param {object} [headers] Response headers.
 * @return {object} Response-like object.
 */
function response(status, headers = {}) {
  return { status, headers: new Headers(headers) }
}

beforeEach(() => {
  localStorage.clear()
  vi.stubGlobal('fetch', vi.fn())
  vi.stubGlobal('location', { search: '', replace: vi.fn() })
})

afterEach(() => {
  vi.useRealTimers()
  vi.unstubAllGlobals()
})

describe('safeRedirect', () => {
  it.each([
    ['/config', '/config'],
    ['/apps?x=1#top', '/apps?x=1#top'],
    [null, '/'],
    ['', '/'],
    ['https://evil.example', '/'],
    ['//evil.example', '/'],
    ['/\\evil.example', '/'],
    ['javascript:alert(1)', '/'],
    ['/login', '/'],
    ['/login?redirect=/x', '/'],
    ['/login/', '/'],
  ])('maps %s to %s', (target, expected) => {
    expect(safeRedirect(target)).toBe(expected)
  })
})

describe('Login data', () => {
  it('starts empty without a remembered username', () => {
    const ctx = createContext()
    expect(ctx.username).toBe('')
    expect(ctx.remember).toBe(false)
    expect(ctx.loggedOut).toBe(false)
    expect(ctx.redirect).toBe('/')
  })

  it('prefills the remembered username and reads the query parameters', () => {
    localStorage.setItem(REMEMBERED_USERNAME_KEY, 'admin')
    globalThis.location.search = '?logged_out=1&redirect=%2Fconfig'
    const ctx = createContext()
    expect(ctx.username).toBe('admin')
    expect(ctx.remember).toBe(true)
    expect(ctx.loggedOut).toBe(true)
    expect(ctx.redirect).toBe('/config')
  })

  it('works when local storage is unavailable', () => {
    vi.spyOn(Storage.prototype, 'getItem').mockImplementation(() => {
      throw new Error('denied')
    })
    expect(createContext().username).toBe('')
    vi.restoreAllMocks()
  })
})

describe('Login submit', () => {
  it('requires both fields before sending anything', async () => {
    const ctx = createContext()
    await ctx.submit()
    expect(fetch).not.toHaveBeenCalled()
    expect(ctx.error).toBe('login.missing_fields')
  })

  it('posts the credentials and continues to the requested page', async () => {
    globalThis.location.search = '?redirect=%2Fapps'
    const ctx = createContext()
    Object.assign(ctx, { username: 'admin', password: 'secret', remember: true })
    fetch.mockResolvedValue(response(200))

    await ctx.submit()

    expect(fetch).toHaveBeenCalledExactlyOnceWith('/api/login', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      credentials: 'same-origin',
      body: JSON.stringify({ username: 'admin', password: 'secret', remember: true }),
    })
    expect(localStorage.getItem(REMEMBERED_USERNAME_KEY)).toBe('admin')
    expect(location.replace).toHaveBeenCalledExactlyOnceWith('/apps')
  })

  it('forgets the username when "stay logged in" is off', async () => {
    localStorage.setItem(REMEMBERED_USERNAME_KEY, 'admin')
    const ctx = createContext()
    Object.assign(ctx, { password: 'secret', remember: false })
    fetch.mockResolvedValue(response(200))

    await ctx.submit()

    expect(localStorage.getItem(REMEMBERED_USERNAME_KEY)).toBeNull()
    expect(location.replace).toHaveBeenCalledWith('/')
  })

  it('shows an error and clears the password for wrong credentials', async () => {
    const ctx = createContext()
    Object.assign(ctx, { username: 'admin', password: 'wrong' })
    fetch.mockResolvedValue(response(401))

    await ctx.submit()

    expect(ctx.error).toBe('login.invalid_credentials')
    expect(ctx.password).toBe('')
    expect(ctx.loading).toBe(false)
    expect(location.replace).not.toHaveBeenCalled()
  })

  it.each([500, 400])('shows a server error for HTTP %s', async status => {
    const ctx = createContext()
    Object.assign(ctx, { username: 'admin', password: 'secret' })
    fetch.mockResolvedValue(response(status))

    await ctx.submit()

    expect(ctx.error).toBe('login.server_error')
  })

  it('shows a network error when the request fails', async () => {
    const ctx = createContext()
    Object.assign(ctx, { username: 'admin', password: 'secret' })
    fetch.mockRejectedValue(new TypeError('offline'))

    await ctx.submit()

    expect(ctx.error).toBe('login.network_error')
    expect(ctx.loading).toBe(false)
  })

  it('locks the form for the time the server asks and unlocks afterwards', async () => {
    vi.useFakeTimers()
    const ctx = createContext()
    Object.assign(ctx, { username: 'admin', password: 'secret' })
    fetch.mockResolvedValue(response(429, { 'Retry-After': '61' }))

    await ctx.submit()
    expect(ctx.lockedSeconds).toBe(61)
    expect(ctx.error).toBe('login.locked:{"minutes":2}')

    await ctx.submit()
    expect(fetch).toHaveBeenCalledOnce()

    vi.advanceTimersByTime(1000)
    expect(ctx.error).toBe('login.locked:{"minutes":1}')
    vi.advanceTimersByTime(60_000)
    expect(ctx.lockedSeconds).toBe(0)
    expect(ctx.error).toBeNull()
    expect(vi.getTimerCount()).toBe(0)
  })

  it('falls back to a one minute lockout without a usable Retry-After header', async () => {
    const ctx = createContext()
    Object.assign(ctx, { username: 'admin', password: 'secret' })
    fetch.mockResolvedValue(response(429))

    await ctx.submit()

    expect(ctx.lockedSeconds).toBe(60)
    clearInterval(ctx.lockTimer)
  })

  it('ignores submits while a request is running', async () => {
    const ctx = createContext()
    Object.assign(ctx, { username: 'admin', password: 'secret', loading: true })
    await ctx.submit()
    expect(fetch).not.toHaveBeenCalled()
  })
})

describe('Login lifecycle', () => {
  it('focuses the password when the username is already known', () => {
    const ctx = createContext()
    ctx.username = 'admin'
    ctx.$refs = { username: { focus: vi.fn() }, password: { focus: vi.fn() } }
    Login.mounted.call(ctx)
    expect(ctx.$refs.password.focus).toHaveBeenCalledOnce()
    expect(ctx.$refs.username.focus).not.toHaveBeenCalled()
  })

  it('focuses the username otherwise and stops the timer on unmount', () => {
    const ctx = createContext()
    ctx.$refs = { username: { focus: vi.fn() }, password: { focus: vi.fn() } }
    Login.mounted.call(ctx)
    expect(ctx.$refs.username.focus).toHaveBeenCalledOnce()

    vi.useFakeTimers()
    ctx.startLockout(5)
    Login.beforeUnmount.call(ctx)
    expect(vi.getTimerCount()).toBe(0)
  })
})
