// The folder Workshop, with a slash at the end. Everything is found from here. Another place: set USM_ROOT
module.exports = (process.env.USM_ROOT || __dirname).replace(/\\/g, '/').replace(/\/*$/, '/');
