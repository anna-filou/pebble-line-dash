// Clay's button manipulator writes innerHTML rather than textContent, so the
// label can carry the mark alongside the words. The image is a data URI, so
// the page needs nothing from the network to draw it.
var kofiLogo = require('./kofi-logo');

module.exports = [
  {
    "type": "heading",
    "defaultValue": "Line Dash"
  },
  {
    "type": "section",
    "items": [
      {
        "type": "heading",
        "defaultValue": "Dial"
      },
      {
        "type": "select",
        "messageKey": "SCALE_STYLE",
        "label": "Scale",
        "defaultValue": 2,
        "options": [
          { "label": "Quarters", "value": 2 },
          { "label": "Tenths", "value": 1 },
          { "label": "Classic", "value": 0 }
        ]
      },
      {
        "type": "select",
        "messageKey": "HOUR_SIZE",
        "label": "Hour numbers",
        "defaultValue": 0,
        "options": [
          { "label": "Standard", "value": 0 },
          { "label": "Large", "value": 1 },
          { "label": "Larger (no minute circle)", "value": 2 },
          { "label": "Largest (no minute circle)", "value": 3 }
        ]
      }
    ]
  },
  {
    "type": "section",
    "items": [
      {
        "type": "heading",
        "defaultValue": "Hand"
      },
      {
        "type": "select",
        "messageKey": "HAND_STYLE",
        "label": "Length",
        "defaultValue": 0,
        "options": [
          { "label": "Needle", "value": 0 },
          { "label": "Short needle", "value": 2 },
          { "label": "Bar across the dial", "value": 1 }
        ]
      },
      {
        "type": "select",
        "messageKey": "MINUTE_STYLE",
        "label": "Minutes",
        "defaultValue": 1,
        "options": [
          { "label": "In a circle", "value": 1 },
          { "label": "Outside the scale", "value": 2 },
          { "label": "Off", "value": 0 }
        ]
      },
      {
        "type": "toggle",
        "messageKey": "MINUTE_COLON",
        "label": "Colon before the minute",
        "defaultValue": false
      },
      {
        "type": "color",
        "messageKey": "ACCENT_COLOR",
        "label": "Color",
        "defaultValue": "FF0000"
      }
    ]
  },
  {
    "type": "section",
    "items": [
      {
        "type": "heading",
        "defaultValue": "Complications"
      },
      {
        "type": "select",
        "messageKey": "DATE_FORMAT",
        "label": "Date",
        "defaultValue": 4,
        "options": [
          { "label": "THU 10", "value": 4 },
          { "label": "10 DEC", "value": 5 },
          { "label": "10.12", "value": 1 },
          { "label": "10/12", "value": 2 },
          { "label": "12/10", "value": 3 },
          { "label": "Off", "value": 0 }
        ]
      },
      {
        "type": "select",
        "messageKey": "BATTERY",
        "label": "Battery",
        "defaultValue": 1,
        "options": [
          { "label": "Icon", "value": 1 },
          { "label": "Percentage", "value": 2 },
          { "label": "Off", "value": 0 }
        ]
      }
    ]
  },
  {
    "type": "button",
    "id": "donate_button",
    "primary": false,
    "defaultValue": '<img src="' + kofiLogo + '" alt="" ' +
        'style="height:1.25em;vertical-align:-0.3em;margin-right:0.45em">' +
        'Buy me a coffee'
  },
  {
    "type": "submit",
    "defaultValue": "Save"
  }
];
