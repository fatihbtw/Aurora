import SunshineVersion from './sunshine_version'

/**
 * @brief GitHub API endpoint for Aurora releases.
 */
export const AURORA_RELEASES_API = 'https://api.github.com/repos/fatihbtw/Aurora/releases'

/**
 * @brief Fetch JSON from GitHub, returning null when the request fails.
 *
 * @param {string} url API URL.
 * @param {typeof fetch} fetchFn Fetch implementation.
 * @return {Promise<any|null>} Parsed JSON, or null for errors such as "no releases yet".
 */
async function fetchJson(url, fetchFn) {
  try {
    const response = await fetchFn(url)
    if (!response.ok) {
      return null
    }
    return await response.json()
  } catch (e) {
    console.error(`Failed to fetch ${url}:`, e)
    return null
  }
}

/**
 * @brief Fetch the latest stable Aurora release.
 *
 * @param {typeof fetch} [fetchFn] Fetch implementation.
 * @return {Promise<SunshineVersion|null>} Latest release, or null when none is published.
 */
export async function fetchLatestRelease(fetchFn = globalThis.fetch) {
  const release = await fetchJson(`${AURORA_RELEASES_API}/latest`, fetchFn)
  return release?.tag_name ? new SunshineVersion(release, null) : null
}

/**
 * @brief Fetch the newest Aurora pre-release.
 *
 * @param {typeof fetch} [fetchFn] Fetch implementation.
 * @return {Promise<SunshineVersion|null>} Newest pre-release, or null when none is published.
 */
export async function fetchLatestPreRelease(fetchFn = globalThis.fetch) {
  const releases = await fetchJson(AURORA_RELEASES_API, fetchFn)
  const release = Array.isArray(releases) ? releases.find(item => item.prerelease && item.tag_name) : null
  return release ? new SunshineVersion(release, null) : null
}
