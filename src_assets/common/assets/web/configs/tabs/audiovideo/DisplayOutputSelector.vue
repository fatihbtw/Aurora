<script setup>
import { computed, onMounted, ref } from 'vue'
import { $tp } from '../../../platform-i18n'
import PlatformLayout from '../../../PlatformLayout.vue'

const props = defineProps({
  platform: String,
  config: Object,
})

const config = ref(props.config)
let _outputNamePlaceholder = '0';
if(props.platform === 'windows') {
  _outputNamePlaceholder = '{de9bb7e2-186e-505b-9e93-f48793333810}';
} else if(props.platform === 'linux' || props.platform === 'freebsd') {
  _outputNamePlaceholder = 'DP-0';
}
const outputNamePlaceholder = _outputNamePlaceholder;  // NOSONAR(javascript:S1481,javascript:S1854): Constant used by vue.js binding for placeholder below

const displays = ref([])
const displaysLoaded = ref(false)
const displaysFailed = ref(false)

/**
 * @brief Load the display devices detected by the host.
 */
async function loadDisplays() {
  displaysFailed.value = false
  try {
    const response = await fetch('./api/displays')
    if (!response.ok) {
      throw new Error(`HTTP ${response.status}`)
    }
    const body = await response.json()
    displays.value = Array.isArray(body.displays) ? body.displays : []
  } catch {
    displays.value = []
    displaysFailed.value = true
  } finally {
    displaysLoaded.value = true
  }
}

/**
 * @brief Build the label shown for one detected display.
 *
 * @param {object} display Display entry returned by /api/displays.
 * @param {function} t Translation function.
 * @return {string} Human-readable label.
 */
function displayLabel(display, t) {
  const name = display.friendly_name || display.display_name || display.device_id
  const parts = []
  if (display.display_name && display.display_name !== name) {
    parts.push(display.display_name)
  }
  if (display.info) {
    const resolution = display.info.resolution
    if (resolution?.width && resolution?.height) {
      parts.push(`${resolution.width}×${resolution.height}`)
    }
    if (display.info.primary) {
      parts.push(t('config.output_name_primary'))
    }
  } else {
    parts.push(t('config.output_name_inactive'))
  }
  return parts.length ? `${name} (${parts.join(', ')})` : name
}

const selectedDisplay = computed({
  get: () => (displays.value.some(display => display.device_id === config.value.output_name) ? config.value.output_name : ''),
  set: value => {
    config.value.output_name = value
  },
})

onMounted(loadDisplays)
</script>

<template>
  <div class="mb-3">
    <label for="output_name_detected" class="form-label">{{ $t('config.output_name_detected') }}</label>
    <div class="input-group mb-1">
      <select id="output_name_detected" class="form-select" v-model="selectedDisplay"
              :disabled="displays.length === 0">
        <option value="">{{ $t('config.output_name_automatic') }}</option>
        <option v-for="display in displays" :key="display.device_id" :value="display.device_id">
          {{ displayLabel(display, $t) }}
        </option>
      </select>
      <button type="button" class="btn btn-outline-secondary" id="output_name_refresh" @click="loadDisplays">
        {{ $t('config.output_name_refresh') }}
      </button>
    </div>
    <div class="form-text mb-3" v-if="displaysLoaded && displays.length === 0">
      {{ displaysFailed ? $t('config.output_name_detect_failed') : $t('config.output_name_none_detected') }}
    </div>
    <label for="output_name" class="form-label">{{ $t('config.output_name') }}</label>
    <input type="text" class="form-control" id="output_name" :placeholder="outputNamePlaceholder"
           v-model="config.output_name"/>
    <div class="form-text">
      {{ $tp('config.output_name_desc') }}<br>
      <PlatformLayout :platform="platform">
        <template #windows>
          <pre style="white-space: pre-line;">
            <b>&nbsp;&nbsp;{</b>
            <b>&nbsp;&nbsp;&nbsp;&nbsp;"device_id": "{de9bb7e2-186e-505b-9e93-f48793333810}"</b>
            <b>&nbsp;&nbsp;&nbsp;&nbsp;"display_name": "\\\\.\\DISPLAY1"</b>
            <b>&nbsp;&nbsp;&nbsp;&nbsp;"friendly_name": "ROG PG279Q"</b>
            <b>&nbsp;&nbsp;&nbsp;&nbsp;...</b>
            <b>&nbsp;&nbsp;}</b>
          </pre>
        </template>
        <template #freebsd>
          <pre style="white-space: pre-line;">
            Info: Detecting displays
            Info: Detected display: HDMI-A-1 connected: true
            Info: Detected display: DP-1 connected: true
            Info: Detected display: DP-2 connected: false
            Info: Detected display: DVI-D-3 connected: false
          </pre>
        </template>
        <template #linux>
          <pre style="white-space: pre-line;">
            Info: Detecting displays
            Info: Detected display: HDMI-A-1 connected: true
            Info: Detected display: DP-1 connected: true
            Info: Detected display: DP-2 connected: false
            Info: Detected display: DVI-D-3 connected: false
          </pre>
        </template>
        <template #macos>
          <pre style="white-space: pre-line;">
            Info: Detecting displays
            Info: Detected display: Monitor-0 (id: 3) connected: true
            Info: Detected display: Monitor-1 (id: 2) connected: true
          </pre>
        </template>
      </PlatformLayout>
    </div>
  </div>
</template>
