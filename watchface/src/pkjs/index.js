var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var customClay = require('./custom-clay');
var clay = new Clay(clayConfig, customClay);

// Emulator only: Clay proxies the config page through a Pebble-era S3 site
// that is HTTP-only — HTTPS-first browsers hang for minutes on it. Serve the
// same proxy page (dev/clay-proxy.html) from disk instead. Never runs on a
// real phone, where Clay opens the config page directly.
if (typeof Pebble === 'undefined' || Pebble.platform === 'pypkjs') {
  var emuGenerateUrl = clay.generateUrl.bind(clay);
  clay.generateUrl = function() {
    return emuGenerateUrl().replace(
      'http://clay.pebble.com.s3-website-us-west-2.amazonaws.com/#',
      'file:///home/padre/dev/pebble_line_dash/watchface/dev/clay-proxy.html#'
    );
  };
}
