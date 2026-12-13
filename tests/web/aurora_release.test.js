import { describe, expect, it, vi } from 'vitest'

import {
  AURORA_RELEASES_API,
  fetchLatestPreRelease,
  fetchLatestRelease,
} from '../../src_assets/common/assets/web/aurora_release'

/**
 * @brief Build a fetch stub that answers one URL.
 *
 * @param {string} expectedUrl URL the stub should receive.
 * @param {object} response Response-like object.
 * @return {Function} Fetch stub.
 */
function fetchReturning(expectedUrl, response) {
  return vi.fn(async url => {
    expect(url).toBe(expectedUrl)
    return response
  })
}

describe('Aurora release checks', () => {
  it('reads releases from the Aurora repository', () => {
    expect(AURORA_RELEASES_API).toBe('https://api.github.com/repos/fatihbtw/Aurora/releases')
  })

  it('returns the latest stable release', async () => {
    const fetchFn = fetchReturning(`${AURORA_RELEASES_API}/latest`, {
      ok: true,
      json: async () => ({ tag_name: 'v2026.1213.120000', name: 'Aurora 2026.1213' }),
    })

    const release = await fetchLatestRelease(fetchFn)

    expect(release.version).toBe('v2026.1213.120000')
    expect(release.versionName).toBe('Aurora 2026.1213')
  })

  it('returns the newest pre-release', async () => {
    const fetchFn = fetchReturning(AURORA_RELEASES_API, {
      ok: true,
      json: async () => [
        { tag_name: 'v2026.1201.0', prerelease: false },
        { tag_name: 'v2026.1213.1', prerelease: true },
      ],
    })

    expect((await fetchLatestPreRelease(fetchFn)).version).toBe('v2026.1213.1')
  })

  it.each([
    ['no release has been published yet', { ok: false, json: async () => ({ message: 'Not Found' }) }],
    ['the release has no tag', { ok: true, json: async () => ({}) }],
  ])('returns no stable release when %s', async (_name, response) => {
    expect(await fetchLatestRelease(vi.fn(async () => response))).toBeNull()
  })

  it.each([
    ['the request fails', { ok: false, json: async () => ({}) }],
    ['the answer is not a list', { ok: true, json: async () => ({ message: 'rate limited' }) }],
    ['there is no pre-release', { ok: true, json: async () => [{ tag_name: 'v1', prerelease: false }] }],
  ])('returns no pre-release when %s', async (_name, response) => {
    expect(await fetchLatestPreRelease(vi.fn(async () => response))).toBeNull()
  })

  it('returns nothing when the network is unavailable', async () => {
    vi.spyOn(console, 'error').mockImplementation(() => {})
    const fetchFn = vi.fn(async () => {
      throw new TypeError('offline')
    })

    expect(await fetchLatestRelease(fetchFn)).toBeNull()
    expect(await fetchLatestPreRelease(fetchFn)).toBeNull()
    vi.restoreAllMocks()
  })
})
