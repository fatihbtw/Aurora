import { describe, expect, it, vi } from 'vitest'

vi.mock('../../src_assets/common/assets/web/Notification.vue', () => ({
  notifyKey: { error: vi.fn() },
}))

import {
  installSessionGuard,
  isProtectedApiRequest,
  loginUrl,
  logout,
} from '../../src_assets/common/assets/web/fetch_utils'

/**
 * @brief Build a fake global scope with a location and a fetch stub.
 *
 * @param {number} status Status the fetch stub responds with.
 * @param {string} [pathname] Current page path.
 * @return {object} Fake scope.
 */
function createScope(status, pathname = '/config') {
  return {
    fetch: vi.fn().mockResolvedValue({ status }),
    location: {
      href: `https://localhost:47990${pathname}`,
      origin: 'https://localhost:47990',
      pathname,
      search: '?tab=av',
      hash: '#video',
      replace: vi.fn(),
    },
  }
}

describe('isProtectedApiRequest', () => {
  const location = createScope(200).location

  it.each([
    ['./api/config', true],
    ['/api/apps', true],
    [new Request('https://localhost:47990/api/logs'), true],
    ['/api/login', false],
    ['/config', false],
    ['https://api.github.com/repos/x/releases', false],
    ['http://[invalid', false],
  ])('classifies %s as %s', (input, expected) => {
    expect(isProtectedApiRequest(input, location)).toBe(expected)
  })
})

describe('loginUrl', () => {
  it('returns to the full current page after logging in', () => {
    expect(loginUrl(createScope(200).location)).toBe('/login?redirect=%2Fconfig%3Ftab%3Dav%23video')
  })
})

describe('installSessionGuard', () => {
  it('redirects to the login page when an API request is unauthorized', async () => {
    const scope = createScope(401)
    installSessionGuard(scope)

    const result = await scope.fetch('./api/config')

    expect(result.status).toBe(401)
    expect(scope.location.replace).toHaveBeenCalledExactlyOnceWith('/login?redirect=%2Fconfig%3Ftab%3Dav%23video')
  })

  it.each([
    ['a successful API request', 200, './api/config', '/config'],
    ['a failed login', 401, '/api/login', '/login'],
    ['an external request', 401, 'https://api.github.com/x', '/config'],
    ['a request made from the login page', 401, '/api/config', '/login'],
  ])('does not redirect for %s', async (_name, status, url, pathname) => {
    const scope = createScope(status, pathname)
    installSessionGuard(scope)
    await scope.fetch(url)
    expect(scope.location.replace).not.toHaveBeenCalled()
  })

  it('wraps fetch only once and ignores scopes without fetch', () => {
    const scope = createScope(200)
    installSessionGuard(scope)
    const guarded = scope.fetch
    installSessionGuard(scope)
    expect(scope.fetch).toBe(guarded)

    const empty = {}
    installSessionGuard(empty)
    expect(empty.fetch).toBeUndefined()
  })
})

describe('logout', () => {
  it('ends the session and opens the login page', async () => {
    const scope = createScope(200)
    await logout(scope)
    expect(scope.fetch).toHaveBeenCalledExactlyOnceWith('/api/logout', { method: 'POST', credentials: 'same-origin' })
    expect(scope.location.replace).toHaveBeenCalledExactlyOnceWith('/login?logged_out=1')
  })

  it('still opens the login page when the request fails', async () => {
    const scope = createScope(200)
    scope.fetch.mockRejectedValue(new TypeError('offline'))
    await logout(scope)
    expect(scope.location.replace).toHaveBeenCalledExactlyOnceWith('/login?logged_out=1')
  })
})
