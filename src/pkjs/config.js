module.exports = [
  {
    type: 'heading',
    defaultValue: 'Straight Forecast PT2 v6.3.3'
  },
  {
    type: 'text',
    defaultValue: 'Designed specifically for Pebble Time 2 with three fixed forecast columns.'
  },
  {
    type: 'section',
    items: [
      {
        type: 'toggle',
        messageKey: 'KEY_USE_24H',
        label: '24-hour time',
        defaultValue: false
      },
      {
        type: 'toggle',
        messageKey: 'KEY_USE_CELSIUS',
        label: 'Use Celsius',
        defaultValue: false
      },
      {
        type: 'toggle',
        messageKey: 'KEY_DATE_DDMM',
        label: 'DD.MM date format',
        defaultValue: true
      }]
  },
  {
    type: 'section',
    items: [
      {
        type: 'select',
        messageKey: 'KEY_THEME',
        label: 'Theme',
        defaultValue: '0',
        options: [
          { label: 'Ocean', value: '0' },
          { label: 'Forest', value: '1' },
          { label: 'Purple', value: '2' },
          { label: 'Sunset', value: '3' },
          { label: 'Monochrome', value: '4' }
        ]
      }
    ]
  },
  {
    type: 'text',
    defaultValue: ''
  },,
  {
    type: 'section',
    items: [
      {
        type: 'heading',
        defaultValue: 'Watch Battery Indicator'
      },
      {
        type: 'text',
        defaultValue: 'Displays the Pebble Time 2 watch battery (not your phone).'
      },
      {
        type: 'text',
        defaultValue: '□ □ □ □  = 0–9%\n■ □ □ □  = 10–34%\n■ ■ □ □  = 35–59%\n■ ■ ■ □  = 60–84%\n■ ■ ■ ■  = 85–100%'
      }
    ]
  }
,
  {
    type: 'submit',
    defaultValue: 'Save'
  }
];
