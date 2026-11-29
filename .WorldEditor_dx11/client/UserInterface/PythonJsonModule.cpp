#include "StdAfx.h"

#ifdef snprintf
#undef snprintf
#endif

#include <json.hpp>

namespace
{
	PyObject* JsonToPyObject(const nlohmann::json& j)
	{
		if (j.is_null())
		{
			Py_INCREF(Py_None);
			return Py_None;
		}

		if (j.is_boolean())
			return PyBool_FromLong(j.get<bool>() ? 1 : 0);

		if (j.is_number_integer())
			return PyInt_FromLong(static_cast<long>(j.get<long long>()));

		if (j.is_number_unsigned())
			return PyInt_FromLong(static_cast<long>(j.get<unsigned long long>()));

		if (j.is_number_float())
			return PyFloat_FromDouble(j.get<double>());

		if (j.is_string())
		{
			const std::string& value = j.get_ref<const std::string&>();
			return PyString_FromStringAndSize(value.c_str(), static_cast<Py_ssize_t>(value.size()));
		}

		if (j.is_array())
		{
			const Py_ssize_t size = static_cast<Py_ssize_t>(j.size());
			PyObject* poList = PyList_New(size);
			if (!poList)
				return nullptr;

			for (Py_ssize_t i = 0; i < size; ++i)
			{
				PyObject* poItem = JsonToPyObject(j[static_cast<size_t>(i)]);
				if (!poItem)
				{
					Py_DECREF(poList);
					return nullptr;
				}
				PyList_SET_ITEM(poList, i, poItem);
			}
			return poList;
		}

		if (j.is_object())
		{
			PyObject* poDict = PyDict_New();
			if (!poDict)
				return nullptr;

			for (const auto& it : j.items())
			{
				PyObject* poValue = JsonToPyObject(it.value());
				if (!poValue)
				{
					Py_DECREF(poDict);
					return nullptr;
				}

				if (PyDict_SetItemString(poDict, it.key().c_str(), poValue) != 0)
				{
					Py_DECREF(poValue);
					Py_DECREF(poDict);
					return nullptr;
				}
				Py_DECREF(poValue);
			}
			return poDict;
		}

		Py_INCREF(Py_None);
		return Py_None;
	}

	bool ParseJsonText(const char* pszText, Py_ssize_t length, PyObject** ppoResult)
	{
		if (!pszText || length < 0)
		{
			PyErr_SetString(PyExc_ValueError, "invalid json text");
			return false;
		}

		try
		{
			nlohmann::json jf = nlohmann::json::parse(pszText, pszText + length);
			PyObject* poResult = JsonToPyObject(jf);
			if (!poResult)
			{
				if (!PyErr_Occurred())
					PyErr_SetString(PyExc_MemoryError, "json conversion failed");
				return false;
			}

			*ppoResult = poResult;
			return true;
		}
		catch (const std::exception& e)
		{
			PyErr_SetString(PyExc_ValueError, e.what());
			return false;
		}
		catch (...)
		{
			PyErr_SetString(PyExc_ValueError, "invalid json");
			return false;
		}
	}
}

PyObject* jsonLoads(PyObject* poSelf, PyObject* poArgs)
{
	char* pszText = nullptr;
	Py_ssize_t length = 0;

	if (PyArg_ParseTuple(poArgs, "s#", &pszText, &length) == 0)
		return nullptr;

	PyObject* poResult = nullptr;
	if (!ParseJsonText(pszText, length, &poResult))
		return nullptr;

	return poResult;
}

PyObject* jsonLoad(PyObject* poSelf, PyObject* poArgs)
{
	PyObject* poFile = nullptr;
	if (!PyArg_ParseTuple(poArgs, "O", &poFile))
		return nullptr;

	PyObject* poRead = PyObject_GetAttrString(poFile, "read");
	if (!poRead)
	{
		PyErr_SetString(PyExc_TypeError, "file object has no read()");
		return nullptr;
	}

	PyObject* poContent = PyObject_CallObject(poRead, nullptr);
	Py_DECREF(poRead);
	if (!poContent)
		return nullptr;

	if (!PyString_Check(poContent))
	{
		Py_DECREF(poContent);
		PyErr_SetString(PyExc_TypeError, "file.read() must return a string");
		return nullptr;
	}

	char* pszText = nullptr;
	Py_ssize_t length = 0;
	if (PyString_AsStringAndSize(poContent, &pszText, &length) == -1)
	{
		Py_DECREF(poContent);
		return nullptr;
	}

	PyObject* poResult = nullptr;
	const bool ok = ParseJsonText(pszText, length, &poResult);
	Py_DECREF(poContent);

	if (!ok)
		return nullptr;

	return poResult;
}

void initjson()
{
	static PyMethodDef s_methods[] =
	{
		{ "loads", jsonLoads, METH_VARARGS },
		{ "load", jsonLoad, METH_VARARGS },
		{ nullptr, nullptr, 0 },
	};

	PyObject* poModule = Py_InitModule("json", s_methods);
	if (!poModule)
		return;

	PyModule_AddStringConstant(poModule, "__doc__", "Built-in JSON parser backed by nlohmann/json.");
}
