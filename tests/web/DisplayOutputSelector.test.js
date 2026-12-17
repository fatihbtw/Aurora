import { flushPromises, mount } from '@vue/test-utils'
import { afterEach, describe, expect, it, vi } from 'vitest'
import { ref } from 'vue'

import DisplayOutputSelector from '../../src_assets/common/assets/web/configs/tabs/audiovideo/DisplayOutputSelector.vue'

const displays = [
  {
    device_id: '{primary-id}',
    display_name: '\\\\.\\DISPLAY1',
    friendly_name: 'ROG PG279Q',
    info: { primary: true, resolution: { width: 2560, height: 1440 } },
  },
  {
    device_id: '{vdd-id}',
    display_name: '\\\\.\\DISPLAY3',
    friendly_name: 'VDD by MTT',
    info: { primary: false, resolution: { width: 1920, height: 1080 } },
  },
  {
    device_id: '{off-id}',
    display_name: '',
    friendly_name: 'Old TV',
    info: null,
  },
]

function mockFetch(response) {
  const fetchMock = vi.fn(response)
  vi.stubGlobal('fetch', fetchMock)
  return fetchMock
}

function mountSelector(config = { output_name: '' }) {
  const wrapper = mount(DisplayOutputSelector, {
    props: { platform: 'windows', config },
    global: {
      mocks: { $t: key => key },
      provide: {
        platform: ref('windows'),
        i18n: { t: key => key },
      },
    },
  })
  return { wrapper, config }
}

afterEach(() => {
  vi.unstubAllGlobals()
  vi.restoreAllMocks()
})

describe('DisplayOutputSelector', () => {
  it('lists the detected displays with resolution and state', async () => {
    const fetchMock = mockFetch(async () => ({ ok: true, json: async () => ({ displays }) }))
    const { wrapper } = mountSelector()
    await flushPromises()

    expect(fetchMock).toHaveBeenCalledWith('./api/displays')
    const options = wrapper.findAll('#output_name_detected option').map(option => option.text())
    expect(options).toEqual([
      'config.output_name_automatic',
      'ROG PG279Q (\\\\.\\DISPLAY1, 2560×1440, config.output_name_primary)',
      'VDD by MTT (\\\\.\\DISPLAY3, 1920×1080)',
      'Old TV (config.output_name_inactive)',
    ])
  })

  it('writes the selected display id to the configuration', async () => {
    mockFetch(async () => ({ ok: true, json: async () => ({ displays }) }))
    const { wrapper, config } = mountSelector()
    await flushPromises()

    await wrapper.find('#output_name_detected').setValue('{vdd-id}')
    expect(config.output_name).toBe('{vdd-id}')
    expect(wrapper.find('#output_name').element.value).toBe('{vdd-id}')

    await wrapper.find('#output_name_detected').setValue('')
    expect(config.output_name).toBe('')
  })

  it('preselects the configured display', async () => {
    mockFetch(async () => ({ ok: true, json: async () => ({ displays }) }))
    const { wrapper } = mountSelector({ output_name: '{vdd-id}' })
    await flushPromises()

    expect(wrapper.find('#output_name_detected').element.value).toBe('{vdd-id}')
  })

  it('shows a hint when no display is detected and reloads on refresh', async () => {
    const fetchMock = mockFetch(async () => ({ ok: true, json: async () => ({ displays: [] }) }))
    const { wrapper } = mountSelector()
    await flushPromises()

    expect(wrapper.find('#output_name_detected').attributes('disabled')).toBeDefined()
    expect(wrapper.text()).toContain('config.output_name_none_detected')

    await wrapper.find('#output_name_refresh').trigger('click')
    await flushPromises()
    expect(fetchMock).toHaveBeenCalledTimes(2)
  })

  it('reports a failed request', async () => {
    mockFetch(async () => ({ ok: false, status: 500, json: async () => ({}) }))
    const { wrapper } = mountSelector()
    await flushPromises()

    expect(wrapper.text()).toContain('config.output_name_detect_failed')
  })
})
